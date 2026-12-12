#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>
#include "BSLib/StdextHash.h"
#include "BSLib/WireCheck.h"

#include "BSLib/DB/Database.h"
#include "EngineCommon/EngineMath.h"             // Vector3
#include "ServerCommon/RefDataShop.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/RefDataDrop.h"
#include "BSLib/SingletonT.h"

// The reference data of SR_ShardManager (ServerCommon\ReferenceData.cpp and
// RefInstanceGenerator.cpp of the original; both names belong to the one static object 0x89b020,
// g_pReferenceData = dword_8a8944).
//
// CShardDB::RegisterRefTables reads every _Ref table into a table entry (CDBTable + list of
// CDBRecStream rows) and calls BuildAllTables, which builds the containers of this object from
// them, table by table in slot order. A row is parsed by a reader (CRefRow::Read overloads) from
// the stream buffer of its record; the containers own the parsed rows.

// ---------------------------------------------------------------------------------------------
// Table entries

// One registered _Ref table: the table and the rows CShardDB selected (records of the table's
// record class). The empty-table check of the builders reads m_listRows' size at +0xC.
struct RefTableEntry
{
    CDBTable*       m_pTable;       // +0
    CDBRecordList   m_listRows;     // +4

    // Former free functions (R4b, RefTableEntry placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // TableRecordSet::dtor (0x61ab60) + delete: the rows go back to the table (asserts when some
    // are left), then the entry is freed.
    void Delete();                                          // 0x61AB60
};

C_ASSERT(sizeof(RefTableEntry) == 16);

// The table vector of CShardDB (index = slot, NULL for a table that was not registered).
typedef std::vector<RefTableEntry*> RefTableVector;

enum
{
    REF_TABLE_SLOT_COUNT = 124,
};

// ---------------------------------------------------------------------------------------------
// Row reader
struct RefAISkill;
struct RefCollectionBookItem;
struct RefCollectionBookTheme;
struct RefDefaultQuestRow;
struct RefEventRewardItemsRow;
struct RefEventRewardRow;
struct RefEventRow;
struct RefGachaItemSetRow;
struct RefGameWorldConfig;
struct RefGameWorldNPC;
struct RefGameWorldPositionRow;
struct RefHiveRow;
struct RefMagicOptGroup;
struct RefNestRow;
struct RefObjCharExtraSkill;
struct RefQuestReward;
struct RefQuestRewardItemsRow;
struct RefRankingActivity;
struct RefRankingContribution;
struct RefRegionRow;
struct RefServerEvent;
struct RefSetItemGroup;
struct RefShopSlot36Row;
struct RefTacticsRow;
struct RefTeleLink;
struct RefTeleportLinkedEvent;
struct RefTeleportRow;
struct RefTriggerBind;
struct RefTriggerEvent;
struct RefScrapItemRule;

class CReferenceData;
struct RefObjItemRange;
struct RefObjItem;
struct ITEM_GRADE_INFO;

// Reads the columns of a CDBRecStream row one after the other (m_nReadPos, m_nFieldCount).
// A column past the end of the row asserts; the original reads a scalar anyway and terminates on
// a string, here the value reads as 0 / stays as it was and the read position goes to the end.
class CRefRow
{
public:
    explicit CRefRow(CDBRecStream* pRow)
        : m_pRow(pRow)
    {
    }

    template <class T>
    CRefRow& operator>>(T& value)
    {
        BS_WIRE_TYPE(T);
        if ((int)(m_pRow->m_nReadPos + sizeof(T)) > (int)m_pRow->m_nWritePos)
        {
            BSAssertFail();
            value = T();
            m_pRow->m_nReadPos = m_pRow->m_nWritePos;
            ++m_pRow->m_nFieldCount;
            return *this;
        }
        value = *(const T*)(m_pRow->m_pBuffer + m_pRow->m_nReadPos);
        m_pRow->m_nReadPos += sizeof(T);
        ++m_pRow->m_nFieldCount;
        return *this;
    }

    // RefDataRow_ReadString (0x4a1e30).
    CRefRow& operator>>(std::string& value);

    // The leading Service column (DWORD) of most tables: FALSE for a row out of service.
    BOOL Service()
    {
        DWORD dwService;
        *this >> dwService;
        return dwService != 0;
    }

    // The ID column: an ID of 0 asserts (the reader then returns 0 and the row is dropped).
    template <class T>
    CRefRow& Id(T& value)
    {
        *this >> value;
        if (!value)
            BSAssertFail();
        return *this;
    }

    // RefData_SkipServiceFilteredColumn (0x49f880): skips the next column by the size its table
    // description gives it (nothing when the description has no such column).
    CRefRow& Skip();

    CDBRecStream* Stream() const
    {
        return m_pRow;
    }

private:
    CDBRecStream* m_pRow;

public:
    // Former free functions (R4b, CRefRow placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // RefData_ReadRegionIdArray10 (0x48ed10): the ten linked regions; 0 for a region without ID.
    int ReadLinkedRegions(RefRegionRow& r);                 // 0x48ED10
    DWORD ReadAccessPermission(RefAccessPermissionOfShop& r); // 0x494160
    DWORD ReadRewardPolicyToSell(RefRewardPolicyToSellPackageItem& r); // 0x494320
    DWORD ReadConditionToSell(RefConditionToSellPackageItem& r); // 0x494570
    // 0x49A680
    int ReadKeyValue4Str(int& nID, std::string& s1, std::string& s2, std::string& s3,
                         std::string& s4);
    // RefGachaItemSet::Read (0x497980): Service (BYTE), the columns and the four Param / Desc pairs;
    // the free parameters of each Desc with a Param are parsed and checked against the item (an
    // error asserts; a durability or slot out of range is clamped). The Service column is the
    // result.
    int Read(RefGachaItemSetRow& r);                        // rewrite helper
    // RefData_ReadIdNameRow (0x493610, _RefEvent): Service (BYTE), ID (0 asserts), Name, a string.
    // A Name of 256 characters or more asserts and drops the row; else Name is stored in lower case.
    int Read(RefEventRow& r);                               // rewrite helper
    // RefData_ReadIdTypeNameRow (0x493740, _RefDefaultQuest): Service (BYTE), ID, a BYTE, Name, a
    // BYTE. A Name of 256 characters or more asserts and drops the row.
    int Read(RefDefaultQuestRow& r);                        // rewrite helper
    // RefData_ReadIdStringRow (0x494730, the shop table of slot 0x24): a DWORD and a string; the
    // DWORD is the result (the key of RefDataShop.cpp's slot 0x24 loader).
    DWORD Read(RefShopSlot36Row& r);                        // rewrite helper
    // RefSetItemGroup::Read (0x492b10): Service (BYTE), ID, four strings that are dropped, a BYTE that
    // is skipped, SetMagicMask; for a row in service the ten MagicOptGroupID columns. An unknown
    // group is reported and kept; a bit of the mask without a group fails the row.
    int Read(RefSetItemGroup& r);                           // rewrite helper
    // RefCollectionBookTheme::Read (0x499e10): Service (BYTE), ID, four strings, CompleteNum. The
    // Service column is the result.
    int Read(RefCollectionBookTheme& r);                    // rewrite helper
    // RefCollectionBookItem::Read (0x499ee0): Service (BYTE), three strings, SlotIndex, two strings.
    int Read(RefCollectionBookItem& r);                     // rewrite helper
    // RefHive::Read 0x4965f0
    int Read(RefHiveRow& r);                                // rewrite helper
    // RefTactics::Read (0x496740): binds the _RefAISkill rows of the tactics by their skill; an AI
    // skill of an unknown skill asserts, is logged and drops the row.
    int Read(RefTacticsRow& r);                             // rewrite helper
    // RefNest::Read 0x496e60
    int Read(RefNestRow& r);                                // rewrite helper
    // 0x4977b0: the rank
    int Read(RefRankingActivity& r);                        // rewrite helper
    // 0x497860: the rank
    int Read(RefRankingContribution& r);                    // rewrite helper
    // RefQuestRewardItems::Read (0x4996f0): 0 out of service, for a quest without a _RefQuestReward
    // row or for an unknown rent item; an unknown item leaves ItemObjID 0.
    int Read(RefQuestRewardItemsRow& r);                    // rewrite helper
    // RefEventReward::Read (0x499990): 0 out of service or for an ID below 10000.
    int Read(RefEventRewardRow& r);                         // rewrite helper
    // RefEventRewardItems::Read (0x499bc0): 0 out of service, for an unknown event reward, item or
    // rent item.
    int Read(RefEventRewardItemsRow& r);                    // rewrite helper
    DWORD Read(RefTreatItemOfShop& r);                      // rewrite helper
    // RefScrapItemPolicy::Read (0x4944e0): the key (b00 << 32 | dw04).
    unsigned __int64 Read(RefScrapItemRule& r);             // rewrite helper
    DWORD Read(RefShopTabGroup& r);                         // rewrite helper
    DWORD Read(RefPricePolicyOfItem& r);                    // rewrite helper
    DWORD Read(RefScrapOfPackageItem& r);                   // rewrite helper
    DWORD Read(RefPackageItem& r);                          // rewrite helper
    DWORD Read(RefShopGoods& r);                            // rewrite helper
    DWORD Read(RefShopTab& r);                              // rewrite helper
    DWORD Read(RefShop& r);                                 // rewrite helper
    DWORD Read(RefShopGroup& r);                            // rewrite helper
    DWORD Read(RefMappingShopGroup& r);                     // rewrite helper
    DWORD Read(RefMappingShopWithTab& r);                   // rewrite helper
    DWORD Read(RefShopItemStockPeriod& r);                  // rewrite helper
    // RefData_ReadRegionLinkRow (0x48eb80): the region ID, 0 for a region without AssocServer. The
    // ID is also stored in the record (+0x30) for CRefInstanceGenerator::LinkRegions.
    int Read(RefRegionRow& r);                              // rewrite helper
    // RefTeleport::Read (0x493870): the ID, 0 out of service. Registers the teleport with its
    // associated object.
    int Read(RefTeleportRow& r);                            // rewrite helper
    // RefTeleLink::Read (0x4930f0): OwnerTeleport, 0 out of service.
    int Read(RefTeleLink& r);                               // rewrite helper
    // RefData_ReadPosRecord (0x498a70), after the Service column.
    void Read(RefGameWorldPositionRow& r);                  // rewrite helper
    // RefTeleportLinkedEvent::Read (0x4932e0): the ID, 0 out of service or for a code name of 256
    // characters or more.
    int Read(RefTeleportLinkedEvent& r);                    // rewrite helper
    // Row readers (the address is the reader of the original). Each returns the row's ID: 0 for a
    // row out of service (or with ID 0), which is then dropped.
    // 0x499f80
    int Read(RefUIString& r);                               // rewrite helper
    // 0x499ff0
    int Read(RefTriggerCategory& r);                        // rewrite helper
    // 0x49a0a0
    int Read(RefTrigger& r);                                // rewrite helper
    // 0x49a180
    int Read(RefTriggerBind& r);                            // rewrite helper
    // 0x49a230
    int Read(RefTriggerCommon& r);                          // rewrite helper
    // 0x49a340
    int Read(RefTriggerEvent& r);                           // rewrite helper
    // 0x49a3c0
    int Read(RefTriggerCondition& r);                       // rewrite helper
    // 0x49a490
    int Read(RefTriggerAction& r);                          // rewrite helper
    // 0x49a550
    int Read(RefTriggerVariable& r);                        // rewrite helper
    // 0x49a620
    int Read(RefGameWorldGroup& r);                         // rewrite helper
    // RefKeyValue4Str::Read 0x49a680 (one function for the four tables).
    int Read(RefShardContentConfig& r);                     // rewrite helper
    int Read(RefTriggerConditionParam& r);                  // rewrite helper
    int Read(RefTriggerActionParam& r);                     // rewrite helper
    int Read(RefGameWorldGroupConfig& r);                   // rewrite helper
    // 0x498700
    int Read(RefGameWorldNPC& r);                           // rewrite helper
    // 0x498930
    int Read(RefGameWorldConfig& r);                        // rewrite helper
    // 0x4989d0
    int Read(RefObjCharExtraSkill& r);                      // rewrite helper
    // 0x4970e0
    int Read(RefAISkill& r);                                // rewrite helper
    // 0x498c70
    int Read(RefServerEvent& r);                            // rewrite helper
    // RefRentItem::Read (0x499240): strKey is the hash_map key.
    int Read(RefRentItem& r, std::string& strKey);          // rewrite helper
    // 0x499410
    int Read(RefQuestReward& r);                            // rewrite helper
    // RefOptionalTeleport::Read (0x4984e0): the ID, 0 out of service; an unknown region is logged.
    int Read(RefOptionalTeleport& r);                       // rewrite helper
    // RefMagicOptGroup::Read (0x492360): the group key (second column), 0 for a row that is
    // dropped.
    DWORD Read(RefMagicOptGroup& r);                     // rewrite helper

public:
    // Former free functions (R4b2, CRefRow placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    DWORD Read(RefDropItemGroupRow& r);                     // 0x4925E0
    template <class T>
    void ReadCondition4(T& r);                              // 0x493C80
    void ReadItemTID(RefShopItemTID& r);                    // 0x493D20
    DWORD Read(RefDropGold& r);                             // 0x4961E0
    int Read(RefDropItemAssign& r, int& nClass);            // 0x4964A0
    void ReadRange(RefObjItemRange& r, BOOL bInc, BOOL bPermill); // rewrite helper
    template <class T, T* (CReferenceData::*pfnFind)(const std::string&, int)>
    BOOL ReadLink(BYTE& btService, DWORD& dwCountry, DWORD& dwLinkID,
                  const char* pszFormat);                   // rewrite helper
    void ReadParams(RefParam* pParam);                      // rewrite helper
};

// ---------------------------------------------------------------------------------------------
// Parsed rows without a struct in RefRecords.h

// _RefGameWorldBindTriggerCategory, _RefTriggerCategoryBindTrigger, _RefTriggerBindEvent /
// Condition / Action, _RefGameWorldBindGameWorldGroup (12 bytes, RefTriggerBind::Read 0x49a180).
struct RefTriggerBind
{
    int              ID;                         // +0
    int              ID1;                        // +4  owner (key of the multimap)
    int              ID2;                        // +8  bound row
};

C_ASSERT(sizeof(RefTriggerBind) == 12);

// _RefTriggerEvent (8 bytes, RefTriggerEvent::Read 0x49a340).
struct RefTriggerEvent
{
    int              ID;                         // +0
    int              Value;                      // +4
};

C_ASSERT(sizeof(RefTriggerEvent) == 8);

// The part of a _RefGameWorldNPC row kept per key (76 bytes, the vector element of
// CReferenceData::m_mapGameWorldNPC). Column names are not known.
struct RefGameWorldNPCEntry
{
    std::string      str00;                      // +0
    WORD             aw1C[4];                    // +1C
    DWORD            adw24[10];                  // +24
};

C_ASSERT(sizeof(RefGameWorldNPCEntry) == 76);

// Parsed _RefGameWorldNPC row (108 bytes, no Service column): InitMembers 0x4a6540 /
// DestroyMembers 0x4a6660.
struct RefGameWorldNPC
{
    int                     ID;                  // +0
    std::string             strKey;              // +4   key of the map
    RefGameWorldNPCEntry    Entry;               // +20
};

C_ASSERT(sizeof(RefGameWorldNPC) == 108);

// Parsed _RefGame_World_Config row (116 bytes): InitMembers 0x4a67e0 / DestroyMembers 0x4a68d0.
struct RefGameWorldConfig
{
    int              ID;                         // +0
    std::string      GroupCodeName128;           // +4   key of the map
    std::string      ValueCodeName128;           // +20
    std::string      Value;                      // +3C
    std::string      Type;                       // +58
};

C_ASSERT(sizeof(RefGameWorldConfig) == 116);

// Parsed _RefObjCharExtraSkill row (84 bytes).
struct RefObjCharExtraSkill
{
    int              RefObjID;                   // +0
    int              aSkillID[20];               // +4
};

C_ASSERT(sizeof(RefObjCharExtraSkill) == 84);

// Readers of the siege tables (CDBRecord records): copy the record columns into the row. The
// return value is what the loader tests (Service, or the key column).
int RefRec_Read(const CRefSiegeFortress& rec, RefSiegeFortress& r);                    // 0x497ea0
int RefRec_Read(const CRefSiegeFortressGuard& rec, RefSiegeFortressGuardData& r);      // 0x497f70
// 0x497f90
int RefRec_Read(const CRefSiegeFortressItemForge& rec, RefSiegeFortressItemForgeData& r);
// 0x497fc0
int RefRec_Read(const CRefSiegeFortressBattleRank& rec, RefSiegeFortressBattleRank& r);
int RefRec_Read(const CRefSiegeStructUpgrade& rec, RefSiegeStructUpgrade& r);          // 0x498000
// 0x498070
int RefRec_Read(const CRefSiegeLvlSummonMonster& rec, RefSiegeLvlSummonMonsterData& r);
void RefRec_Read(const CRefSiegeFortressRewards& rec, RefSiegeFortressRewardsData& r); // 0x498090
int RefRec_Read(const CRefSiegeBlessBuff& rec, RefSiegeBlessBuffData& r);              // 0x4980b0
int RefRec_Read(const CRefSiegeDungeon& rec, RefSiegeDungeonData& r);                  // 0x4980b0
int RefRec_Read(const CRefSiegeQuest& rec, RefSiegeQuest& r);                          // 0x4980d0
int RefRec_Read(const CRefSiegeQuestReward& rec, RefSiegeQuestRewardData& r);          // 0x498110

// Parsed _RefServerEvent row (92 bytes): RefServerEvent::InitMembers 0x4a6a80 / DestroyMembers
// 0x514270. Column names are not known.
struct RefServerEvent
{
    BYTE             Service;                    // +0
    DWORD            ID;                         // +4   key of the map
    BYTE             b08;                        // +8
    DWORD            dw0C;                       // +C
    std::string      str10;                      // +10
    TIMESTAMP_STRUCT tsBegin;                    // +2C
    TIMESTAMP_STRUCT tsEnd;                      // +3C
    BYTE             b4C;                        // +4C
    BYTE             b4D;                        // +4D
    WORD             w4E;                        // +4E
    BYTE             b50;                        // +50  (after a column that is read and dropped)
    DWORD            dw54;                       // +54
    BYTE             b58;                        // +58
};

C_ASSERT(sizeof(RefServerEvent) == 92);

// _RefServerEventReward row (24 bytes, vftable 0x78d284). The one virtual reads the row: the
// base row from _RefServerEventReward, the derived part from the table of its type.
struct RefServerEventReward
{
public:
    enum
    {
        TYPE_EXP_UP_FOR_PLAYERS = 1,
        TYPE_PLAIN = 2,
        TYPE_SPAWN_MONSTER = 3,
    };

    // RefServerEventReward::vf00 (0x498ea0): FALSE for a row out of service or of an unknown
    // server event.
    virtual BOOL Read(CRefRow& row);

    BYTE             Service;                    // +4
    DWORD            ID;                         // +8   key of the reward map
    DWORD            ServerEventID;              // +C
    DWORD            dw10;                       // +10
    BYTE             b14;                        // +14
    BYTE             Type;                       // +15  TYPE_*
    BYTE             b16;                        // +16
};

C_ASSERT(sizeof(RefServerEventReward) == 24);

// _RefServerEventReward_ExpUPForPlayers (36 bytes, vftable 0x78d28c).
struct RefServerEventReward_ExpUPForPlayers : public RefServerEventReward
{
public:
    // CopyBase (0x498fe0) twice: the base columns are copied, the rest is left as it is.
    explicit RefServerEventReward_ExpUPForPlayers(const RefServerEventReward& base)
        : RefServerEventReward(base)
    {
    }

    // 0x499010: FALSE for a row without its first column; the two percentages are clamped to
    // [0, 1].
    virtual BOOL Read(CRefRow& row);

    DWORD            dw18;                       // +18
    float            fRate1;                     // +1C  percent / 100
    float            fRate2;                     // +20  percent / 100
};

C_ASSERT(sizeof(RefServerEventReward_ExpUPForPlayers) == 36);

// _RefServerEventReward_SpawnMonster (40 bytes, vftable 0x78d294).
struct RefServerEventReward_SpawnMonster : public RefServerEventReward
{
public:
    explicit RefServerEventReward_SpawnMonster(const RefServerEventReward& base)
        : RefServerEventReward(base)
    {
    }

    // 0x499190: always TRUE.
    virtual BOOL Read(CRefRow& row);

    WORD             w18;                        // +18  a DWORD column kept as WORD
    Vector3          vPos;                       // +1C the spawn position
};

C_ASSERT(sizeof(RefServerEventReward_SpawnMonster) == 40);

// Parsed _RefRentItem row (60 bytes, InitMembers 0x513e80); the key string is not part of it.
struct RefRentItem
{
    DWORD               dw00;                    // +0
    BYTE                b04;                     // +4
    BYTE                b05;                     // +5
    DWORD               dwFlags;                 // +8   bit 1: the value list below is read
    TIMESTAMP_STRUCT    ts0C;                    // +C
    TIMESTAMP_STRUCT    ts1C;                    // +1C
    std::vector<DWORD>  vecValue;                // +2C  up to 5 values

    // sub_6AD800 (row in eax; SR_GameServer CGObjPC::vf139, the binding options of a new item):
    // bit 1 of dwFlags (the value list) is clear; then the item may go onto an existing stack.
    BOOL HasNoValueList() const;
    // sub_6AD810 (row in eax; SR_GameServer CInstanceRentItemInfo::SetFromRentItem): 0 for an
    // empty list, else the first value. BUG(GS-2690): the random pick (rand() % count) only
    // runs for a count below 1, which cannot happen there; the first value is always taken.
    DWORD PickValue() const;
};

C_ASSERT(sizeof(RefRentItem) == 60);

// Parsed _RefQuestReward row (156 bytes): InitMembers 0x4a6ee0 / DestroyMembers 0x513d30.
struct RefQuestReward
{
    DWORD            QuestID;                    // +0   key of the map
    BYTE             b04;                        // +4
    BYTE             b05;                        // +5
    DWORD            dw08;                       // +8
    DWORD            dw0C;                       // +C
    DWORD            dw10;                       // +10
    DWORD            dw14;                       // +14
    int              n18;                        // +18  > 0 only for the temple quests
    std::string      QuestCodeName;              // +1C
    BYTE             b38;                        // +38
    BYTE             b39;                        // +39
    DWORD            dw3C;                       // +3C
    std::string      str40;                      // +40
    DWORD            dw5C;                       // +5C
    std::string      str60;                      // +60
    DWORD            dw7C;                       // +7C
    std::string      str80;                      // +80
};

C_ASSERT(sizeof(RefQuestReward) == 156);

// Parsed TAB_REFAISKILL row (44 bytes, InitMembers in CRefInstanceGenerator::LoadAISkill
// 0x4a4560).
struct RefAISkill
{
    // The game server's sub_71FD20 (the implicit constructor; the row is read by
    // RefAISkill::Read after operator new(0x2C), sub_6B5570).
    RefAISkill()
        : TacticsID(0), b20(0), dw24(0), dw28(0)
    {
    }

    DWORD            TacticsID;                 // +0   key of the multimap
    std::string      SkillCodeName;              // +4
    BYTE             b20;                        // +20
    DWORD            dw24;                       // +24
    DWORD            dw28;                       // +28
};

C_ASSERT(sizeof(RefAISkill) == 44);

// RefQuest_LoadRow (0x497550, RefData_CopyRecord_497570 is the copy): the ID, 0 out of service.
int RefRec_Read(const CRefQuest& rec, RefQuest& r);
// RefGameWorld_CopyRow (0x4976d0, RefData_CopyRecord_4976E0 is the copy): the ID.
int RefRec_Read(const CRefGameWorld& rec, RefGameWorld& r);
// RefData_CopyRowHeader_497760: the ID.
int RefRec_Read(const CRefClimate& rec, RefClimateData& r);
// RefGachaNpcMap_CopyRow (0x497e80): NPC_ID; the Service column is copied, not checked.
int RefRec_Read(const CRefGachaNpcMap& rec, RefGachaNpcMapData& r);
// RefData_CopyGachaCode (0x4978e0): CodeName128 and GachaSetID; the key is GachaSetID.
int RefRec_Read(const CRefGachaCode& rec, RefGachaCode& r);

// The _RefObjCommon row (RefDataObj.h).
struct RefObjCommon;
typedef RefObjCommon RefObjCommonRow;

// _RefSkillMastery row (36 bytes).
typedef RefSkillMasteryData RefSkillMasteryRow;

// ---------------------------------------------------------------------------------------------
// Rows of tables whose readers are not ported yet: placeholders of the size the loader
// allocates. Replace each by the real row when its table is ported.

// _RefRegion row (176 bytes, RefData_RecCtor_RefRegion 0x4dd630 / RecDtor 0x4dd520), read by
// RefData_ReadRegionLinkRow (0x48eb80, RefDataTeleport.cpp).
struct RefTeleportLinkedEvent;

struct RefRegionRow
{
    WORD                wRegionID;               // +0
    BYTE                IsBattleField;           // +2
    RefClimateData*     pClimate;                // +4   NULL without Climate
    DWORD               MaxCapacity;             // +8
    DWORD               AssocObjID;              // +C
    int                 AssocServer;             // +10  from _RefRegionBindAssocServer
    std::string         AssocFile256;            // +14
    std::string         AreaName;                // +30
    std::string         ContinentName;           // +4C
    RefRegionRow*       apLinkedRegion[10];      // +68  LinkedRegion_1..10
    std::vector<RefObjCommon*> vecStruct;        // +90  the structures (RefObj_AddUniqueLinkedID)
    std::vector<RefTeleportLinkedEvent*> vecEventZone; // +A0  the game server's "OBJECT" zones

    RefRegionRow();

    // sub_6A2E20 (region in eax, zone pushed; CMap::Initialize, game server only, Map.cpp):
    // vecEventZone.push_back.
    void AddEventZone(RefTeleportLinkedEvent* pZone);
};

C_ASSERT(FIELD_OFFSET(RefRegionRow, AreaName) == 0x30);
C_ASSERT(FIELD_OFFSET(RefRegionRow, apLinkedRegion) == 0x68);
C_ASSERT(sizeof(RefRegionRow) == 0xB0);

struct RefTeleportRow;

// One restriction of a teleport link (Restrict<n>, Data<n>_1, Data<n>_2).
struct RefTeleLinkRestrict
{
    DWORD               Restrict;                // +0
    DWORD               Data1;                   // +4
    DWORD               Data2;                   // +8
};

// _RefTeleLink row (28 bytes, RefTeleLink::InitMembers 0x515860, RefTeleLink::Read 0x4930f0),
// owned by the teleport it leaves from.
struct RefTeleLink
{
    RefTeleportRow*     pTargetTeleport;         // +0
    DWORD               Fee;                     // +4
    BYTE                RestrictBindMethod;      // +8
    BYTE                RunTimeTeleportMethod;   // +9
    BYTE                CheckResult;             // +A
    std::vector<RefTeleLinkRestrict> vecRestrict; // +C  the restrictions with Restrict != 0

    RefTeleLink();
};

C_ASSERT(sizeof(RefTeleLink) == 0x1C);

// _RefTeleport row (76 bytes, RefData_RecCtor_RefTeleport 0x4d2f50 / RecDtor 0x4dd380, read by
// RefTeleport::Read 0x493870).
struct RefTeleportRow
{
    DWORD               ID;                      // +0
    std::string         CodeName128;             // +4
    RefRegionRow*       pGenRegion;              // +20
    WORD                w24;                     // +24  always 0
    short               GenPos_X;                // +26
    short               GenPos_Y;                // +28
    short               GenPos_Z;                // +2A
    WORD                GenAreaRadius;           // +2C  (CBattleArenaInfo::GetGatePosition)
    RefObjCommonRow*    pAssocRefObj;            // +30
    BYTE                CanBringCOS;             // +34
    std::vector<RefTeleLink*> vecLink;           // +38  owned
    WORD                GenWorldID;              // +48

    RefTeleportRow();
    ~RefTeleportRow();

    // Former free functions (R4b2, RefTeleportRow placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // sub_4884C0 (teleport in ecx, ID in edi): the link to the teleport dwTargetID, NULL without one.
    RefTeleLink* FindLink(DWORD dwTargetID);                // 0x4884C0
    void AddLink(RefTeleLink* pLink);                       // 0x493C00
    // 0x4CCB10 (teleport in ecx, index in esi; sub_4F2B50): link nIndex, NULL out of range.
    RefTeleLink* GetLink(int nIndex) const;                 // 0x4CCB10
    // sub_4CCB50 (teleport in eax; CGObjPC::vf309, sub_4F2B50): the number of links.
    int GetLinkCount() const;                               // 0x4CCB50
};

C_ASSERT(FIELD_OFFSET(RefTeleportRow, pAssocRefObj) == 0x30);
C_ASSERT(FIELD_OFFSET(RefTeleportRow, vecLink) == 0x38);
C_ASSERT(sizeof(RefTeleportRow) == 0x4C);
// _RefEventZone row (RefTeleportLinkedEvent, RefDataTeleport.h).
struct RefTeleportLinkedEvent;
typedef RefTeleportLinkedEvent RefEventZoneRow;
// _RefEvent row (60 bytes, RecCtor 0x4d3040 / RecDtor 0x4dd200). Column names are not known.
struct RefEventRow
{
    RefEventRow()
        : ID(0)
    {
    }

    DWORD            ID;                         // +0   key of the map
    std::string      Name;                       // +4   lower case
    std::string      str20;                      // +20
};

C_ASSERT(sizeof(RefEventRow) == 0x3C);

// _RefDefaultQuest row (36 bytes, RecCtor 0x4d30a0 / RecDtor 0x4dd140).
struct RefDefaultQuestRow
{
    RefDefaultQuestRow()
        : ID(0), b04(0), b05(0)
    {
    }

    DWORD            ID;                         // +0   key of the map
    BYTE             b04;                        // +4
    BYTE             b05;                        // +5   the column after the name
    std::string      Name;                       // +8
};

C_ASSERT(sizeof(RefDefaultQuestRow) == 0x24);
// _RefGachaItemSet row (0x9C bytes, RefDataMisc.h).
struct RefGachaItemSetRow;
// _RefAbilityByItemOptLevel row (16 bytes, vftable of RefAbilityByItemOptLevel; ctor 0x498140).
// The one virtual reads a row and returns its key in the maps of the item option levels:
// RefItemID in the high DWORD, OptLevel in the low one (0 for a row that is dropped).
struct RefAbilityByItemOptLevel
{
public:
    RefAbilityByItemOptLevel()
        : ID(0), RefItemID(0), OptLevel(0)
    {
    }

    // 0x498160: Service (BYTE), ID, RefItemID, OptLevel. 0 for a row out of service or of an
    // unknown item (message box); else the ID is stored in the row (CRefAbilityByItemOptLevel
    // +0x30, what FindRowInTable looks for). pAbility is not used.
    virtual unsigned __int64 Read(CDBRecStream* pRow, CDBRecStream* pAbility);

    DWORD            ID;                         // +4
    DWORD            RefItemID;                  // +8
    BYTE             OptLevel;                   // +C
};

C_ASSERT(sizeof(RefAbilityByItemOptLevel) == 0x10);

// _RefSkillByItemOptLevel row (20 bytes, ctor 0x498260).
struct RefSkillByItemOptLevel : public RefAbilityByItemOptLevel
{
public:
    RefSkillByItemOptLevel()
        : SkillID(0)
    {
    }

    // 0x498280: the ability columns from pAbility, then the skill; 0 for an unknown or a
    // passive skill (message box).
    virtual unsigned __int64 Read(CDBRecStream* pRow, CDBRecStream* pAbility);

    WORD             SkillID;                    // +10
};

C_ASSERT(sizeof(RefSkillByItemOptLevel) == 0x14);

// _RefMagicOptByItemOptLevel row (24 bytes, ctor 0x498350).
struct RefMagicOptByItemOptLevel : public RefAbilityByItemOptLevel
{
public:
    RefMagicOptByItemOptLevel()
        : MagicOptID(0), Value(0)
    {
    }

    // 0x498370: the ability columns from pAbility, then the magic option and its value (two
    // more columns are skipped); 0 for an unknown item or magic option or a value out of the
    // range of the option's level (message box).
    virtual unsigned __int64 Read(CDBRecStream* pRow, CDBRecStream* pAbility);

    WORD             MagicOptID;                 // +10
    DWORD            Value;                      // +14
};

C_ASSERT(sizeof(RefMagicOptByItemOptLevel) == 0x18);

typedef RefAbilityByItemOptLevel RefItemOptLevelRow;
// _RefShopTab, _RefShop, _RefPackageItem, _RefShopGroup, _RefShopTabGroup (RefDataShop.h).
typedef RefShopTab RefShopTabRow;
typedef RefShop RefShopRow;
typedef RefPackageItem RefPackageItemRow;
typedef RefShopGroup RefShopGroupRow;
typedef RefShopTabGroup RefShopTabGroupRow;
// The rows of the shop table of slot 36, which is never registered (RefData_AddRowRefShopSlot36
// 0x4d1c80, reader 0x494730).
struct RefShopSlot36Row
{
    DWORD            dw00;                       // +0   TODO(type)
    std::string      str04;                      // +4
};

C_ASSERT(sizeof(RefShopSlot36Row) == 0x20);

// _RefShopItemStockPeriod, the scrap item rules and the shop mappings (RefDataShop.h).
typedef RefShopItemStockPeriod RefShopItemStockPeriodRow;
typedef RefScrapItemRule RefScrapItemRuleRow;
typedef RefMappingShopGroup RefMappingShopGroupRow;
typedef RefMappingShopWithTab RefMappingShopWithTabRow;
// TAB_REFTACTICS row (188 bytes, RecCtor 0x4d30f0 / RecDtor 0x4dd0b0: only the string and the
// map are initialised). Column names are not known; there is no Service column.
struct RefTacticsRow
{
    DWORD            TacticsID;                  // +0   key of the map
    DWORD            dw04;                       // +4
    BYTE             b08;                        // +8
    DWORD            dw0C;                       // +C
    BYTE             b10;                        // +10
    DWORD            dw14;                       // +14
    BYTE             b18;                        // +18
    DWORD            dw1C;                       // +1C
    BYTE             ab20[4];                    // +20
    DWORD            dw24;                       // +24
    BYTE             b28;                        // +28
    DWORD            adw2C[8];                   // +2C
    BYTE             b4C;                        // +4C
    DWORD            adw50[8];                   // +50
    BYTE             b70;                        // +70
    DWORD            dw74;                       // +74
    BYTE             b78;                        // +78
    BYTE             b79;                        // +79
    DWORD            dw7C;                       // +7C
    BYTE             b80;                        // +80
    DWORD            dw84;                       // +84
    BYTE             b88;                        // +88
    BYTE             b89;                        // +89
    DWORD            dw8C;                       // +8C
    DWORD            dw90;                       // +90
    std::string      str94;                      // +94
    std::map<DWORD, RefAISkill*> mapAISkill;     // +B0  skill ID -> its _RefAISkill row

    // sub_6AB1D0 (row in eax, skill ID pushed; AI::CTactics::AddSkill, game server only,
    // AITactics.cpp): the _RefAISkill row of the skill, NULL without one.
    RefAISkill* FindAISkill(DWORD dwSkillID);
};

C_ASSERT(FIELD_OFFSET(RefTacticsRow, str94) == 0x94);
C_ASSERT(sizeof(RefTacticsRow) == 0xBC);

// TAB_REFNEST row (60 bytes, built in RefData_AddRowRefNest 0x4d1e40).
struct RefNestRow
{
    RefNestRow()
        : NestID(0), HiveID(0), TacticsID(0), RegionDBID(0), InitialDir(0), Radius(0),
          GenerateRadius(0), ChampionGenPercentage(0), DelayTimeMin(0), DelayTimeMax(0),
          MaxTotalCount(0), Flag(0), Respawn(1), Type(0)
    {
    }

    DWORD            NestID;                     // +0   key of the map
    DWORD            HiveID;                     // +4
    DWORD            TacticsID;                  // +8
    WORD             RegionDBID;                 // +C
    float            LocalPosX;                  // +10  not initialised
    float            LocalPosY;                  // +14
    float            LocalPosZ;                  // +18
    WORD             InitialDir;                 // +1C
    DWORD            Radius;                     // +20
    DWORD            GenerateRadius;             // +24
    DWORD            ChampionGenPercentage;      // +28
    DWORD            DelayTimeMin;               // +2C
    DWORD            DelayTimeMax;               // +30
    DWORD            MaxTotalCount;              // +34
    BYTE             Flag;                       // +38
    BYTE             Respawn;                    // +39
    BYTE             Type;                       // +3A
};

C_ASSERT(sizeof(RefNestRow) == 0x3C);

// TAB_REFHIVE row (48 bytes, RecCtor 0x4dcff0 / RecDtor 0x4dcf80).
struct RefHiveRow
{
    RefHiveRow()
        : HiveID(0), KeepMonsterCountType(0), OverwriteMaxTotalCount(0), MonsterCountPerPC(0.0f),
          SpawnSpeed(0), MaxIncrease(0), GameWorldID(1), HatchObjType(0)
    {
    }

    DWORD            HiveID;                     // +0   key of the map
    BYTE             KeepMonsterCountType;       // +4
    DWORD            OverwriteMaxTotalCount;     // +8
    float            MonsterCountPerPC;          // +C
    DWORD            SpawnSpeed;                 // +10
    DWORD            MaxIncrease;                // +14
    BYTE             Flag;                       // +18  not initialised
    WORD             GameWorldID;                // +1A
    WORD             HatchObjType;               // +1C
    std::vector<DWORD> vecNest;                  // +20  NestIDs of the hive's nests (LoadNest)
};

C_ASSERT(sizeof(RefHiveRow) == 0x30);
// _RefMonster_AssignedItemRndDrop, _RefDropItemGroup: see RefDataDrop.h.

// _RefMagicOptGroup row (112 bytes, vftable of RefMagicOptGroup; ctor 0x514690, dtor 0x514740).
// Column names are not known.
struct RefMagicOptGroup
{
public:
    RefMagicOptGroup()
        : Type(0), MagicOptID(0), MLevel(0), CustomValue(0), dw30(0), dw50(0)
    {
    }

    virtual ~RefMagicOptGroup()
    {
    }

    BYTE             Type;                       // +4   1, 2: magic option, 3: skill
    std::string      CodeName;                   // +8
    DWORD            MagicOptID;                 // +24  magic option (WORD) or skill
    BYTE             MLevel;                     // +28
    DWORD            CustomValue;                // +2C  0 or a value of the option's range
    DWORD            dw30;                       // +30
    std::string      str34;                      // +34
    DWORD            dw50;                       // +50
    std::string      str54;                      // +54
};

C_ASSERT(sizeof(RefMagicOptGroup) == 0x70);

// The 0xA0-byte rows of slot 0x5F (_RefAlchemyMerit) that CRefInstanceGenerator::
// LoadGameWorldPositions (0x4adb60) keeps per index (RefData_ReadPosRecord 0x498a70; dtor
// 0x50a420).
struct RefGameWorldPositionRow
{
    BYTE                bIndex;                  // +0   index into m_vecGameWorldPosition
    BYTE                bKey;                    // +1   key in that map
    std::string         str04;                   // +4
    float               af20[4];                 // +20
    __int64             an30[3];                 // +30
    std::string         astr48[3];               // +48
};

C_ASSERT(FIELD_OFFSET(RefGameWorldPositionRow, astr48) == 0x48);
C_ASSERT(sizeof(RefGameWorldPositionRow) == 0xA0);
// Parsed _RefQuestRewardItems row (140 bytes): InitMembers 0x4a71b0 (only the strings) /
// DestroyMembers 0x513c50. Column names are not known.
struct RefQuestRewardItemsRow
{
    DWORD            QuestID;                    // +0   key of the quest map
    BYTE             b04;                        // +4   key of the group map
    DWORD            ItemObjID;                  // +8   object of the item code name column, or 0
    std::string      str0C;                      // +C
    DWORD            dw28;                       // +28
    DWORD            dw2C;                       // +2C
    std::string      str30;                      // +30  "xxx" or the code name of a rent item
    DWORD            dw4C;                       // +4C
    std::string      str50;                      // +50
    DWORD            dw6C;                       // +6C
    std::string      str70;                      // +70
};

C_ASSERT(sizeof(RefQuestRewardItemsRow) == 0x8C);

// Parsed _RefEventReward row (124 bytes): InitMembers 0x4a72e0 / DestroyMembers 0x513ad0.
struct RefEventRewardRow
{
    DWORD            ID;                         // +0   key of the map, 10000 and up
    BYTE             b04;                        // +4
    BYTE             b05;                        // +5
    DWORD            dw08;                       // +8
    DWORD            dw0C;                       // +C
    DWORD            dw10;                       // +10
    DWORD            dw14;                       // +14
    BYTE             b18;                        // +18
    BYTE             b19;                        // +19
    DWORD            dw1C;                       // +1C
    std::string      str20;                      // +20
    DWORD            dw3C;                       // +3C
    std::string      str40;                      // +40
    DWORD            dw5C;                       // +5C
    std::string      str60;                      // +60
};

C_ASSERT(sizeof(RefEventRewardRow) == 0x7C);

// Parsed _RefEventRewardItems row (108 bytes): InitMembers 0x4a74b0 / DestroyMembers 0x513a20.
struct RefEventRewardItemsRow
{
    DWORD            EventRewardID;              // +0   key of the reward map
    DWORD            ItemObjID;                  // +4   key of the item map
    DWORD            dw08;                       // +8
    float            f0C;                        // +C
    std::string      str10;                      // +10  "xxx" or the code name of a rent item
    DWORD            dw2C;                       // +2C
    std::string      str30;                      // +30
    DWORD            dw4C;                       // +4C
    std::string      str50;                      // +50
};

C_ASSERT(sizeof(RefEventRewardItemsRow) == 0x6C);

// _RefSetItemGroup row (20 bytes): RefSetItemGroup::InitMembers 0x5145c0 / DestroyMembers
// 0x514570.
struct RefSetItemGroup
{
    RefSetItemGroup()
        : ID(0), SetMagicMask(0)
    {
    }

    // The game server's sub_6A7320 (mask in eax, row in ecx; CSetMagicOptionOP::
    // GetSetMagicOptGroup): the group of the mask bit; a bit without a group is halved until
    // one has a group. 0 for a mask of 0 or no group below it.
    DWORD GetMagicOptGroup(DWORD dwMask);

    DWORD                   ID;                  // +0   key of the map
    DWORD                   SetMagicMask;        // +4   bit n: MagicOptGroupID n is set
    std::map<DWORD, DWORD>  mapMagicOptGroup;    // +8   mask bit -> magic option group key
};

C_ASSERT(sizeof(RefSetItemGroup) == 0x14);

// _RefHWANLevel row (100 bytes): RefIdBytePairs::InitMembers 0x514bb0; up to 5 (ID, BYTE)
// pairs (RefData_ReadIdBytePairs5 0x497620).
struct RefIdBytePairs
{
    RefIdBytePairs()
    {
        vecPair.reserve(5);
    }

    std::vector<std::pair<DWORD, BYTE> > vecPair; // +0
    std::string             str10;               // +10
    std::string             str2C;               // +2C
    std::string             str48;               // +48
};

C_ASSERT(sizeof(RefIdBytePairs) == 0x64);

// _RefCollectionBook_Item row (152 bytes): RefCollectionBookItem::InitMembers 0x513770 /
// DestroyMembers 0x513670.
struct RefCollectionBookItem
{
    RefCollectionBookItem()
        : Service(0), SlotIndex(0), ThemeID(0)
    {
    }

    BYTE             Service;                    // +0
    std::string      ItemCodeName;               // +4   key of the item map, an object
    std::string      str20;                      // +20
    std::string      ThemeCodeName;              // +3C
    DWORD            SlotIndex;                  // +58
    std::string      str5C;                      // +5C
    std::string      str78;                      // +78
    DWORD            ThemeID;                    // +94  set by ValidateCollectionBook
};

C_ASSERT(sizeof(RefCollectionBookItem) == 0x98);

// _RefCollectionBook_Theme row (140 bytes): RefCollectionBookTheme::InitMembers 0x4a7670 /
// DestroyMembers 0x5138f0.
struct RefCollectionBookTheme
{
    RefCollectionBookTheme()
        : Service(0), ID(0), CompleteNum(0)
    {
    }

    BYTE             Service;                    // +0
    DWORD            ID;                         // +4   key of the ID map
    std::string      CodeName;                   // +8   key of the theme map
    std::string      str24;                      // +24
    std::string      str40;                      // +40
    std::string      str5C;                      // +5C
    DWORD            CompleteNum;                // +78  the highest slot index
    std::vector<RefCollectionBookItem*> vecItem; // +7C  by slot index (0 is not used)
};

C_ASSERT(sizeof(RefCollectionBookTheme) == 0x8C);

// ---------------------------------------------------------------------------------------------
// Containers that own their rows

// The member containers whose destructor deletes every mapped row before the container goes
// (the *_DeleteValues part of the member destructors 0x4ee670 ...).
template <class TBase>
class CRefOwnerMap : public TBase
{
public:
    ~CRefOwnerMap()
    {
        for (typename TBase::iterator it = this->begin(); it != this->end(); ++it)
            delete it->second;
        this->clear();
    }
};

// ---------------------------------------------------------------------------------------------
// CRefCharGen (_RefCharGenData, vftable 0x78d29c): the objects a new character may be created
// with, per race (3) and gender (2).

struct CRefCharGenGender
{
    std::vector<DWORD>      vecCharObjID;        // +0
    std::vector<DWORD>      vecItemObjID;        // +10
};

C_ASSERT(sizeof(CRefCharGenGender) == 0x20);

// CRefCharGen::RaceEntry_ctor (0x50bb40): two genders.
struct CRefCharGenRace
{
    CRefCharGenRace()
    {
        vecGender.resize(2);
    }

    std::vector<CRefCharGenGender> vecGender;    // +0
};

C_ASSERT(sizeof(CRefCharGenRace) == 0x10);

class CRefCharGen
{
public:
    // 0x50b450 (+ InitRaceVector 0x50b580): three races.
    CRefCharGen()
    {
        m_vecRace.resize(3);
    }

    // 0x4ef0e0 (vf00 0x4ef170 is the deleting destructor).
    virtual ~CRefCharGen()
    {
    }

    std::vector<CRefCharGenRace> m_vecRace;      // +4
    stdext::hash_set<int>   m_setObjID;          // +14  every object of the table

public:
    // Former free functions (R4b2, CRefCharGen placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    void AddEntry(int nRefObjID);                           // rewrite helper
    // CRefCharGen::IsAllowedItem (0x48d990): the item is in the table and fits race and gender.
    BOOL IsAllowedItem(int nItemID, BYTE btRace, BYTE btGender); // rewrite helper
    // CRefCharGen::ReadRow (0x4a4190) / AddEntry (0x48d790) / AddItemByRace (0x48e900) /
    // AddItemToRaceList (0x48d670).
    int ReadRow(CRefRow& row);                              // rewrite helper
    // CRefCharGen::ValidateNewCharacter (0x48d8d0): a player character and up to 4 start items.
    BOOL ValidateNewCharacter(int nRefObjID, const int* anItemID); // rewrite helper
};

C_ASSERT(sizeof(CRefCharGen) == 0x3C);

// ---------------------------------------------------------------------------------------------
// Ranking packets (the object at CReferenceData+0x990)

// A packet buffer with a vftable (0x78d2a4, deleting destructor 0x4ec720).
class CStreamBuffer
{
public:
    CStreamBuffer()
        : m_pBuffer(NULL), m_nReadPos(0), m_nWritePos(0), m_nCapacity(0)
    {
    }

    virtual ~CStreamBuffer()
    {
        if (m_pBuffer)
        {
            operator delete(m_pBuffer);
            m_pBuffer = NULL;
        }
        m_nReadPos = 0;
        m_nWritePos = 0;
        m_nCapacity = 0;
        m_pBuffer = NULL;
    }

    BYTE*           m_pBuffer;                   // +4
    int             m_nReadPos;                  // +8
    int             m_nWritePos;                 // +C
    int             m_nCapacity;                 // +10
};

C_ASSERT(sizeof(CStreamBuffer) == 0x14);

// The ranking list packets per type (trader, robber, hunter), filled by
// BuildRankingActivityTable (0x4a9240) / BuildRankingContributionTable (0x4a9550).
struct RefRankingPackets
{
    // 0x4a8f10.
    RefRankingPackets();
    // 0x4a9130.
    ~RefRankingPackets();

    std::vector<CStreamBuffer*> m_vecActivity;   // +0
    std::vector<CStreamBuffer*> m_vecContribution; // +10
};

C_ASSERT(sizeof(RefRankingPackets) == 0x20);

// ---------------------------------------------------------------------------------------------
// Magic option and drop class tables (the object at CReferenceData+0x268, RefMagicOptData of
// the analysis; filled by slots 7, 8, 0x29..0x34)

// Magic option parameter descriptors (mfunc_*): built from Param1..Param5 of a _RefMagicOpt row
// by the parameter code (Param1). Random() rolls a value, GetMin / GetMax give its range.
struct mfunc_desc
{
public:
    mfunc_desc()
        : m_dwCode(0), m_dw08(0)
    {
    }

    virtual ~mfunc_desc()
    {
    }

    // mfunc_desc::vf01 (0x42ff80): pParam = Param1..Param5.
    virtual void Init(const int* pParam)
    {
        m_dwCode = pParam[0];
    }
    virtual DWORD Random() = 0;
    virtual DWORD GetMin() = 0;
    virtual DWORD GetMax() = 0;

    DWORD            m_dwCode;                   // +4   Param1
    DWORD            m_dw08;                     // +8
};

// One value (Param3), ctor 0x42e9b0.
struct mfunc_single_value : public mfunc_desc
{
public:
    mfunc_single_value()
        : m_dw0C(0), m_dwValue(0)
    {
    }

    virtual void Init(const int* pParam);        // 0x430520
    virtual DWORD Random();                      // 0x525690: always 0
    virtual DWORD GetMin();                      // 0x430460
    virtual DWORD GetMax();                      // 0x430460

    DWORD            m_dw0C;                     // +C   Param2
    DWORD            m_dwValue;                  // +10  Param3
};

C_ASSERT(sizeof(mfunc_single_value) == 0x14);

// A range (Param3 .. Param4), ctor 0x42ea10.
struct mfunc_single_range : public mfunc_desc
{
public:
    mfunc_single_range()
        : m_dw0C(0), m_dwMin(0), m_dwMax(0)
    {
    }

    virtual void Init(const int* pParam);        // 0x4304f0
    virtual DWORD Random();                      // 0x430470
    virtual DWORD GetMin();                      // 0x430460
    virtual DWORD GetMax();                      // 0x430450

    DWORD            m_dw0C;                     // +C   Param2
    DWORD            m_dwMin;                    // +10  Param3
    DWORD            m_dwMax;                    // +14  Param4
};

C_ASSERT(sizeof(mfunc_single_range) == 0x18);

// Up to six values (the non-zero WORDs of Param2..Param4, high WORD first), ctor 0x42ea70,
// dtor 0x42ebb0.
struct mfunc_6_values : public mfunc_desc
{
public:
    mfunc_6_values()
        : m_dw0C(0)
    {
    }

    virtual void Init(const int* pParam);        // 0x42ff00
    virtual DWORD Random();                      // 0x42fec0
    virtual DWORD GetMin();                      // 0x42fe80: the first value
    virtual DWORD GetMax();                      // 0x42fdb0: the last value

    DWORD            m_dw0C;                     // +C   Param2
    std::vector<DWORD> m_vecValue;               // +10
};

C_ASSERT(sizeof(mfunc_6_values) == 0x20);

// An item a magic option applies to (12 bytes, RefMagicOpt::ParseAvailItemType 0x42ec20).
struct RefMagicOptAvailItem
{
    enum
    {
        KIND_TYPE_ID = 0,                        // dwValue: TypeID (TID3 2 = any weapon)
        KIND_OBJECT = 1,                         // dwValue: the RefObjCommonRow
    };

    DWORD_PTR        dwValue;                    // +0
    int              nKind;                      // +4   KIND_*
    int              nReqClass;                  // +8   minimum item class (always 0)

    // Former free functions (R4b2, RefMagicOptAvailItem placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // RefMagicOptAvailItem::IsApplicableToItem (0x430890).
    BOOL IsApplicableToItem(const RefObjCommonRow* pObj) const; // 0x430890
};

C_ASSERT(sizeof(RefMagicOptAvailItem) == 12);

struct RefMagicOptGroupByName;

// One _RefMagicOpt row (40 bytes, InitMembers 0x51d810; dtor 0x4fa460): the entry of
// RefMagicOptTables::m_mapMagicOptLevel.
struct RefMagicOptLevel
{
    RefMagicOptLevel()
        : ID(0), MLevel(0), dwProb(0), Weight(0), pDesc(NULL), pGroup(NULL)
    {
    }

    ~RefMagicOptLevel()
    {
        if (pDesc)
        {
            delete pDesc;
            pDesc = NULL;
        }
    }

    WORD             ID;                         // +0
    DWORD            MLevel;                     // +4
    DWORD            dwProb;                     // +8   Prob * 1000000
    DWORD            Weight;                     // +C
    mfunc_desc*      pDesc;                      // +10  owned
    RefMagicOptGroupByName* pGroup;              // +14
    std::vector<RefMagicOptAvailItem> vecAvailItem; // +18

    // Former free functions (R4b2, RefMagicOptLevel placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // RefMagicOptLevel::CountApplicableParams (0x42f590): TRUE when one item of the level applies.
    BOOL CountApplicableParams(const RefObjCommonRow* pObj) const; // 0x42F590
};

C_ASSERT(sizeof(RefMagicOptLevel) == 0x28);

// The rows of one MOptName128 (76 bytes, InitMembers 0x51dc20; dtor 0x4fa110).
struct RefMagicOptGroupByName
{
    RefMagicOptGroupByName()
        : dwParamCode(0), bNoPlus(FALSE), bHasAt(FALSE), dwParam10(0)
    {
    }

    std::string      MOptName128;                // +0
    DWORD            dwParamCode;                // +1C  Param1 ("ID" of FindMagicOptById)
    BOOL             bNoPlus;                    // +20  AttrType has no '+': slot of the assign
    BOOL             bHasAt;                     // +24  AttrType has an '@'
    std::vector<RefMagicOptLevel*> vecLevel;     // +28  not owned
    std::vector<DWORD> vecExcFunc;               // +38  ExcFunc1..6 up to the first 0
    DWORD            dwParam10;                  // +48

    // The game server's sub_72F410 (group in edi; _AddMagicOptions; defined in
    // ServerCommon\RefItemDrop.cpp): a level picked by dwProb (running total against
    // (rand2 << 15 | rand1) % 1000000), NULL when the total stays below the draw.
    RefMagicOptLevel* PickLevelByProb() const;

    // Former free functions (R4b2, RefMagicOptGroupByName placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // RefMagicOptGroupByName::LoadFromRow (0x42f620).
    void LoadFromRow(const RefMagicOpt& row);               // 0x42F620
    // RefMagicOpt::FindLevelEntryById (0x51c8f0): the level of a group with this ID.
    RefMagicOptLevel* FindLevelEntryById(WORD wID) const;   // 0x51C8F0
};

C_ASSERT(sizeof(RefMagicOptGroupByName) == 0x4C);

// The magic options an item type may get (value of MagOptEachLevelTable, 32 bytes, ctor
// 0x51cab0 / dtor 0x51c670): by RefMagicOptGroupByName::bNoPlus.
struct MagOptEachLevelSlots
{
    // MagOptEachLevelSlots::AddUnique (0x51c930): a group already there asserts.
    void AddUnique(RefMagicOptGroupByName* pGroup);

    std::vector<RefMagicOptGroupByName*> avecGroup[2]; // +0
};

C_ASSERT(sizeof(MagOptEachLevelSlots) == 0x20);

// Key TID3 | TID4 << 16 (_RefMagicOptAssign); one table per Race (country), the static array
// 0x89bc80 (ctor 0x519a40 / dtor 0x519a90).
typedef std::map<DWORD, MagOptEachLevelSlots> MagOptEachLevelTable;

enum
{
    MAGOPT_EACH_LEVEL_TABLE_COUNT = 4,
};

extern MagOptEachLevelTable g_aMagOptEachLevelTable[MAGOPT_EACH_LEVEL_TABLE_COUNT];

// MagOptEachLevelTable::GetOrInsert (0x51c9a0): a key already there asserts.
MagOptEachLevelSlots* MagOptEachLevelTable_GetOrInsert(MagOptEachLevelTable& table, DWORD dwKey);
// MagOptEachLevelTable::Find (0x51dc90): NULL for an unknown key.
MagOptEachLevelSlots* MagOptEachLevelTable_Find(MagOptEachLevelTable& table, DWORD dwKey);

// MagOptEachLevel_FindByID (0x49e780): the level of a group with this MLevel.
RefMagicOptLevel* MagOptEachLevel_FindByID(const RefMagicOptGroupByName* pGroup, DWORD dwMLevel);
// MagOptEachLevel_IsValueInRange (0x4a0dc0).
BOOL MagOptEachLevel_IsValueInRange(const RefMagicOptGroupByName* pGroup, DWORD dwValue,
                                    DWORD dwMLevel);
// RefObj_IsEquipItem (0x51ac90, RefDataObj.cpp).
BOOL RefObj_IsEquipItem(const RefObjCommonRow* pObj);
// RefData_GetMagicOptAssignForItem (0x51acc0): NULL for an item that is no equipment.
MagOptEachLevelSlots* RefData_GetMagicOptAssignForItem(const RefObjCommonRow* pObj);
// RefData_FindAssignedMagicOptEntry (0x51aba0): searches the first slot of the item's assign
// entry for a group with a level of this ID.
BOOL RefData_FindAssignedMagicOptEntry(WORD wID, const RefObjCommonRow* pObj,
                                       RefMagicOptGroupByName*& pGroup,
                                       RefMagicOptLevel*& pLevel, DWORD& dwIndex);
// RefData_IsMagicOptEntryAllowed (0x51ad30): no equipment allows only 0.
BOOL RefData_IsMagicOptEntryAllowed(const RefObjCommonRow* pObj, WORD wID);

// RefMagicOptData::SlotGroup_ctor (0x50f0d0): one drop class, per country (0..2) the entries
// by class index.
struct RefDropClassSlot
{
    std::vector<RefDropClassEntry> aEntry[3];    // +0
    BYTE                    b30;                 // +30  set by BuildDropClassTables only

    // Former free functions (R4b, RefDropClassSlot placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    void AddItem(unsigned int nClass, const RefDropItemAssign& assign); // 0x51DDA0
    // The game server's sub_724120 (country in eax, class index in ecx; slot, level limit,
    // fall-back flag pushed; sub_725600, sub_725990, sub_726A70; RefItemDrop.cpp): country 3
    // picks 0 or 1 at random (others outside 0 .. 2 assert, NULL). An entry without items falls
    // back by b30 classes with bFallback 1. Then the entry's PickItem; equipment (TypeID2 1)
    // whose first required level is above nMaxReqLevel makes the class step down by b30 and the
    // next draw take an item of the same TypeID (PickItemOfType). The item is kept when
    // rand() % 100 is not above its dw08 (percent); NULL otherwise.
    const RefDropItemAssign* PickItem(int nCountry, int nClass, int nMaxReqLevel,
                                      int bFallback);                       // 0x724120
};

C_ASSERT(sizeof(RefDropClassSlot) == 0x34);

enum
{
    REF_DROP_CLASS_SEL_COUNT = 11,
    REF_DROP_CLASS_SLOT_COUNT = 22,
};

class RefMagicOptTables
{
public:
    typedef CRefOwnerMap<std::map<DWORD, RefDropGold*> > DropGoldMap;
    typedef CRefOwnerMap<std::map<DWORD, RefDropOptLevelSel*> > DropOptLevelSelMap;
    typedef CRefOwnerMap<std::map<DWORD, RefDropClassSel*> > DropClassSelMap;

    // 0x50eb40.
    RefMagicOptTables();
    // 0x4f87f0.
    ~RefMagicOptTables();

    // CRefInstanceGenerator::BuildMagicOptTable (0x51a780, slot 7): the rows in service, one
    // level per row, grouped by MOptName128.
    void BuildMagicOptTable(CDBRecordList& listRows);
    // CRefInstanceGenerator::BuildMagicOptAssignTables (0x51aa70, slot 8): fills
    // g_aMagOptEachLevelTable.
    void BuildMagicOptAssignTables(CDBRecordList& listRows);
    // CRefInstanceGenerator::FindMagicOptByCodeName (0x51a930): case insensitive.
    RefMagicOptGroupByName* FindMagicOptByCodeName(const std::string& strName);
    // CRefInstanceGenerator::FindMagicOptById (0x51a9c0): by the parameter code.
    RefMagicOptGroupByName* FindMagicOptById(DWORD dwParamCode);
    // CRefInstanceGenerator::FindMagicOptLevelEntry (0x51aa10).
    RefMagicOptLevel* FindMagicOptLevelEntry(WORD wID);
    // RefData_FindMagicOption (0x46fa50): the descriptor of a magic option (NULL for an
    // unknown one); its MLevel goes to *pdwMLevel when given.
    mfunc_desc* FindMagicOption(WORD wID, DWORD* pdwMLevel);
    // The game server's sub_7243E0 (level in eax, this pushed; defined in
    // ServerCommon\RefItemDrop.cpp): GoldMin of the _RefDropGold row of the level, 0 without
    // one. The formulas use it as the value of a level.
    int GetDropGoldMin(DWORD dwLevel);
    // The game server's sub_727EF0 (name in eax, this in ecx, object pushed; defined in
    // ServerCommon\RefItemDrop.cpp): level 1 of the magic option of the code name applies to
    // the object (RefMagicOptLevel::CountApplicableParams); FALSE for an unknown option or without a
    // level 1.
    BOOL IsApplicableByName(const std::string& strName, const RefObjCommonRow* pObj);
    // The game server's sub_724400 (__stdcall this; sub_726A70; defined in
    // ServerCommon\RefItemDrop.cpp): the option level of a drop from m_mapDropOptLevelSel by
    // a (rand2 << 15 | rand1) % 1000000 draw (g_nRandLow / g_nRandHigh): the first row in key
    // order whose Prob is not below the draw gives Level (1 .. 8) - 1; 0 otherwise.
    int PickDropOptLevel();                                                 // 0x724400
    // The game server's sub_724330 (level in eax, this pushed; defined in
    // ServerCommon\RefItemDrop.cpp): the gold of a drop from the _RefDropGold row of the level:
    // 0 without a row or when rand() % 101 is above Prob, else GoldMin + (GoldMax - GoldMin) *
    // rand() / 32767 (GoldMax below GoldMin asserts and goes on).
    int PickDropGold(DWORD dwLevel);                                        // 0x724330
    // The game server's sub_7244F0 (selector in eax, this, key, rate, divisor pushed; sub_725990,
    // sub_726A70; defined in ServerCommon\RefItemDrop.cpp): the class index of the drop class
    // selector nSel (0 .. 10, asserted) for the key: a (rand2 << 15 | rand1) draw modulo 1000000
    // / dwDivisor, divided by fRate unless fRate is within 0.000001 of 1, through lower_bound of
    // the selector's map; -1 without the selector or past its last total.
    int PickDropClass(int nSel, DWORD dwKey, float fRate, DWORD dwDivisor);  // 0x7244F0

    DWORD                   m_adw00[36];         // +0   the first 23 are 8
    DropGoldMap             m_mapDropGold;       // +90  slot 0x28, by level
    DropOptLevelSelMap      m_mapDropOptLevelSel; // +9C  slot 0x29
    std::map<int, int>      m_mapLevelBand;      // +A8  level -> band (42 entries)
    DropClassSelMap         m_amapDropClassSel[REF_DROP_CLASS_SEL_COUNT]; // +B4  slots 0x2A..0x33
    RefDropClassSlot        m_aDropClass[REF_DROP_CLASS_SLOT_COUNT]; // +138  slot 0x34
    std::vector<RefMagicOptGroupByName*> m_vecMagicOptGroup; // +5B0  slot 7
    std::map<WORD, RefMagicOptLevel*> m_mapMagicOptLevel; // +5C0  slot 7, by ID
};

C_ASSERT(FIELD_OFFSET(RefMagicOptTables, m_mapDropGold) == 0x90);
C_ASSERT(FIELD_OFFSET(RefMagicOptTables, m_mapLevelBand) == 0xA8);
C_ASSERT(FIELD_OFFSET(RefMagicOptTables, m_amapDropClassSel) == 0xB4);
C_ASSERT(FIELD_OFFSET(RefMagicOptTables, m_aDropClass) == 0x138);
C_ASSERT(FIELD_OFFSET(RefMagicOptTables, m_vecMagicOptGroup) == 0x5B0);
C_ASSERT(FIELD_OFFSET(RefMagicOptTables, m_mapMagicOptLevel) == 0x5C0);
C_ASSERT(sizeof(RefMagicOptTables) == 0x5CC);

// ---------------------------------------------------------------------------------------------
// CReferenceData

// Registers the object as g_pReferenceData before the members are built and clears it after
// they are gone (an empty base of the original: the check and store come first in 0x50a9b0,
// the clear last in 0x4ec7a0).
class CReferenceData;

class CReferenceDataInstance
{
protected:
    CReferenceDataInstance();
    ~CReferenceDataInstance();
};

#ifdef SR_GAMESERVER
struct GOBJ_HWAN_BONUS;         // SR_GameServer\GObjChar.h
#endif

class CReferenceData : public CReferenceDataInstance
{
public:
    typedef CRefOwnerMap<std::map<DWORD, RefRegionRow*> >        RefRegionMap;
    typedef std::vector<RefLevelData*>                          RefLevelVector;
    typedef CRefOwnerMap<std::map<DWORD, RefClimateData*> >      RefClimateMap;
    typedef std::vector<RefInstanceWorldRegionData*>            RefInstanceWorldRegionVector;
    typedef std::vector<RefInstanceWorldStartPosData*>          RefInstanceWorldStartPosVector;
    typedef stdext::hash_map<int, RefObjCommonRow*>             RefObjHashMap;
    typedef stdext::hash_map<std::string, RefObjCommonRow*>     RefObjByCodeNameHashMap;
    typedef CRefOwnerMap<std::map<DWORD, RefTeleportRow*> >      RefTeleportMap;
    typedef std::map<std::string, RefTeleportRow*>              RefTeleportByCodeNameMap;
    typedef CRefOwnerMap<std::map<DWORD, RefEventZoneRow*> >     RefEventZoneMap;
    typedef CRefOwnerMap<std::map<DWORD, RefEventRow*> >         RefEventMap;
    typedef CRefOwnerMap<std::map<DWORD, RefDefaultQuestRow*> >  RefDefaultQuestMap;
    typedef std::vector<RefGachaItemSetRow*>                    RefGachaItemSetVector;
    typedef CRefOwnerMap<std::map<DWORD, RefGachaItemSetRow*> >  RefWinLoseRewardSetMap;
    typedef CRefOwnerMap<std::map<DWORD, RefWinLoseRewardSetMap*> > RefWinLoseRewardMap;
    typedef CRefOwnerMap<std::map<DWORD, RefGachaNpcMapData*> >  RefGachaNpcMapMap;
    typedef CRefOwnerMap<std::map<DWORD, RefGachaCode*> >        RefGachaCodeMap;
    typedef std::vector<RefItemOptLevelRow*>                    RefItemOptLevelVector;
    // Key: RefItemID << 32 | OptLevel (RefAbilityByItemOptLevel::Read).
    typedef std::map<unsigned __int64, RefItemOptLevelVector>   RefItemOptLevelMap;
    typedef CRefOwnerMap<std::map<DWORD, RefSetItemGroup*> >     RefSetItemGroupMap;
    typedef CRefOwnerMap<std::map<DWORD, RefShopTabRow*> >       RefShopTabMap;
    typedef CRefOwnerMap<std::map<DWORD, RefShopRow*> >          RefShopMap;
    typedef CRefOwnerMap<std::map<DWORD, RefPackageItemRow*> >   RefPackageItemMap;
    typedef CRefOwnerMap<std::map<DWORD, RefShopGroupRow*> >     RefShopGroupMap;
    typedef CRefOwnerMap<std::map<DWORD, RefShopTabGroupRow*> >  RefShopTabGroupMap;
    typedef CRefOwnerMap<std::map<DWORD, RefShopSlot36Row*> >    RefShopSlot36Map;
    typedef CRefOwnerMap<std::map<DWORD, RefShopItemStockPeriodRow*> > RefShopItemStockPeriodMap;
    typedef std::multimap<unsigned __int64, RefScrapItemRuleRow*> RefScrapItemRuleMap;
    typedef std::vector<RefMappingShopGroupRow*>                RefMappingShopGroupVector;
    typedef std::vector<RefMappingShopWithTabRow*>              RefMappingShopWithTabVector;
    // Two-level indexes by an int key, then by code name (FindShopGroup 0x49e870 ...).
    typedef std::map<int, std::map<std::string, RefShopGroupRow*>*> RefShopGroupByCodeNameMap;
    typedef std::map<int, std::map<std::string, RefShopRow*>*>  RefShopByCodeNameMap;
    typedef std::map<int, std::map<std::string, RefPackageItemRow*>*> RefPackageItemByCodeNameMap;
    typedef std::map<int, std::map<std::string, RefShopTabRow*>*> RefShopTabByCodeNameMap;
    typedef std::map<int, std::map<std::string, RefShopTabGroupRow*>*>
        RefShopTabGroupByCodeNameMap;
    typedef CRefOwnerMap<std::map<DWORD, RefTacticsRow*> >       RefTacticsMap;
    typedef CRefOwnerMap<std::map<DWORD, RefNestRow*> >          RefNestMap;
    typedef CRefOwnerMap<std::map<DWORD, RefHiveRow*> >          RefHiveMap;
    typedef std::multimap<DWORD, RefAISkill*>                   RefAISkillMap;
    typedef std::vector<RefMonsterAssignedItemRndDropRow*>      RefMonsterAssignedItemRndDropVector;
    typedef std::map<DWORD, std::vector<RefDropItemGroupRow*> > RefDropItemGroupMap;
    typedef std::vector<RefMagicOptGroup*>                   RefMagicOptGroupVector;
    typedef std::map<DWORD, RefMagicOptGroupVector>             RefMagicOptGroupMap;
    typedef CRefOwnerMap<std::map<DWORD, RefSkillMasteryRow*> >  RefSkillMasteryMap;
    typedef CRefOwnerMap<std::map<DWORD, RefSkill*> >            RefSkillMap;
    typedef std::map<std::string, RefSkill*>                    RefSkillByCodeNameMap;
    typedef CRefOwnerMap<std::map<DWORD, RefQuest*> >            RefQuestMap;
    typedef std::vector<RefObjCommonRow*>                       RefObjVector;
    // Monsters by level (140).
    typedef std::vector<RefObjVector>                           RefObjListVector;
    // Monsters by kind (3: Chinese, European, other) and level (140).
    typedef std::vector<RefObjListVector>                       RefObjBandVector;
    typedef std::vector<RefIdBytePairs*>                        RefHWANLevelVector;
    // Siege guards / guild mercenaries by code name, 140 slots by level.
    typedef stdext::hash_map<std::string, RefObjVector*>        RefObjByLevelHashMap;
    typedef CRefOwnerMap<std::map<DWORD, RefGameWorld*> >        RefGameWorldMap;
    typedef stdext::hash_map<std::string, RefGameWorld*>        RefGameWorldByCodeNameHashMap;
    typedef std::vector<RefRegionBindAssocServerData*>          RefRegionBindAssocServerVector;
    typedef std::map<std::string, RefObjVector>                 RefObjListByCodeNameMap;
    typedef std::map<DWORD, RefObjVector>                       RefObjListByIDMap;
    typedef std::map<std::string, RefShardContentConfig*>       RefShardContentConfigMap;
    typedef std::multimap<std::string, RefUIString*>            RefUIStringMap;
    typedef std::multimap<int, RefTriggerBind*>                 RefTriggerBindMap;
    typedef std::map<int, RefTriggerBind*>                      RefTriggerBindUniqueMap;
    typedef std::map<int, RefTriggerCategory*>                  RefTriggerCategoryMap;
    typedef std::map<int, RefTrigger*>                          RefTriggerMap;
    typedef std::multimap<int, RefTriggerVariable*>             RefTriggerVariableMap;
    typedef std::map<int, RefTriggerCommon*>                    RefTriggerCommonMap;
    typedef std::map<int, RefTriggerEvent*>                     RefTriggerEventMap;
    typedef std::map<int, RefTriggerCondition*>                 RefTriggerConditionMap;
    typedef std::map<int, RefTriggerAction*>                    RefTriggerActionMap;
    typedef std::multimap<std::string, RefTriggerConditionParam*> RefTriggerConditionParamMap;
    typedef std::multimap<std::string, RefTriggerActionParam*>  RefTriggerActionParamMap;
    typedef std::map<int, RefGameWorldGroup*>                   RefGameWorldGroupMap;
    typedef std::multimap<std::string, RefGameWorldGroupConfig*> RefGameWorldGroupConfigMap;
    typedef std::vector<RefSiegeFortress*>                      RefSiegeFortressVector;
    typedef std::multimap<int, RefSiegeFortressGuardData*>      RefSiegeFortressGuardMap;
    typedef std::multimap<int, RefSiegeFortressItemForgeData*>  RefSiegeFortressItemForgeMap;
    typedef std::vector<RefSiegeFortressBattleRank*>            RefSiegeFortressBattleRankVector;
    typedef std::vector<RefSiegeStructUpgrade*>                 RefSiegeStructUpgradeVector;
    typedef std::vector<RefSiegeLvlSummonMonsterData*>          RefSiegeSummonByLevelVector;
    typedef std::map<DWORD, RefSiegeSummonByLevelVector*>       RefSiegeLvlSummonMonsterMap;
    typedef std::multimap<int, RefSiegeFortressRewardsData*>    RefSiegeFortressRewardsMap;
    typedef std::map<DWORD, RefSiegeBlessBuffData*>             RefSiegeBlessBuffMap;
    typedef std::map<DWORD, RefSiegeDungeonData*>               RefSiegeDungeonMap;
    typedef std::multimap<int, RefSiegeQuest*>                  RefSiegeQuestMap;
    typedef std::multimap<int, RefSiegeQuestRewardData*>        RefSiegeQuestRewardMap;
    typedef std::vector<RefGameWorldNPCEntry>                   RefGameWorldNPCVector;
    typedef std::map<std::string, RefGameWorldNPCVector>        RefGameWorldNPCMap;
    typedef std::map<int, RefObjCharExtraSkill*>                RefObjCharExtraSkillMap;
    // A multimap: a group has many values (the readers walk lower_bound .. upper_bound).
    typedef std::multimap<std::string, RefGameWorldConfig*>     RefGameWorldConfigMap;
    typedef std::vector<RefObjCommonRow*>                       RefSpecialItemVector;
    // Per game world: the positions by index.
    typedef std::map<BYTE, RefGameWorldPositionRow*>            RefGameWorldPositionMap;
    typedef std::vector<RefGameWorldPositionMap>                RefGameWorldPositionVector;
    typedef std::map<DWORD, RefServerEvent*>                    RefServerEventMap;
    typedef std::map<DWORD, RefServerEventReward*>              RefServerEventRewardMap;
    typedef std::multimap<DWORD, DWORD>                         RefServerEventRewardIdMap;
    typedef stdext::hash_map<std::string, RefRentItem*>         RefRentItemHashMap;
    typedef std::map<DWORD, RefQuestReward*>                    RefQuestRewardMap;
    // Quest ID -> BYTE -> the items in insertion order.
    typedef std::map<DWORD, RefQuestRewardItemsRow*>            RefQuestRewardItemList;
    typedef std::map<BYTE, RefQuestRewardItemList*>             RefQuestRewardItemGroupMap;
    typedef std::map<DWORD, RefQuestRewardItemGroupMap*>        RefQuestRewardItemsMap;
    typedef std::map<DWORD, RefEventRewardRow*>                 RefEventRewardMap;
    typedef std::map<DWORD, RefEventRewardItemsRow*>            RefEventRewardItemList;
    typedef std::map<DWORD, RefEventRewardItemList*>            RefEventRewardItemsMap;
    typedef std::map<DWORD, RefCollectionBookTheme*>            RefCollectionBookThemeByIDMap;
    typedef std::map<std::string, RefCollectionBookTheme*>      RefCollectionBookThemeMap;
    typedef std::map<std::string, RefCollectionBookItem*>       RefCollectionBookItemMap;
    typedef CRefOwnerMap<std::map<DWORD, RefOptionalTeleport*> > RefOptionalTeleportMap;

    // Static object of the original (dynamic initializer 0x50a9b0; SR_GameServer 0x7158F0, the
    // object 0xD16C80): sets g_pReferenceData.
    CReferenceData();
    // 0x4ec7a0 (the atexit destructor of the static object; SR_GameServer 0x6F8950, the same body
    // and member order): frees the rows of the containers
    // that do not own them, then the members go in reverse order.
    ~CReferenceData();

    // GetSingleton_CRefInstanceGenerator (0x41c5c0): asserts when there is no object.
    static CReferenceData* GetInstance();


    // RefData_HashFindAt108 (0x42e280): the object row of an id, NULL when there is none.
    RefObjCommonRow* FindRefObj(INT_PTR nRefObjID);
    // The lookups below return NULL when there is no such row.
    RefRegionRow* FindRegion(DWORD dwID);                               // 0x42db00
    RefGameWorld* FindGameWorld(DWORD dwID);                            // 0x42dc30
    // RefData_HashFindObjAt144 (0x42de30).
    RefObjCommonRow* FindRefObjByCodeName(const std::string& strCodeName);
    RefSkillMasteryRow* FindSkillMastery(DWORD dwID);                   // 0x46f7f0
    RefSkill* FindSkill(DWORD dwID);                                    // 0x46f920
    // CRefGameWorldMgr::FindByCodeName (0x41ae20).
    RefGameWorld* FindGameWorldByCodeName(const std::string& strCodeName);
    // SR_GameServer 0x6BC4B0 / 0x6BC760 (kind in eax, level in ecx, reference data pushed; the
    // trade sub_60BF30; game server only, defined in SR_GameServer\TrijobMgr.cpp): a random monster of
    // m_vecThiefMonster / m_vecHunterMonster for the kind (asserted below 3) and the highest
    // level band up to the level (at most band 139) that holds one; NULL without one.
    RefObjCommonRow* PickThiefMonster(DWORD dwKind, int nLevel);
    // SR_GameServer 0x60B960 (reference data in eax, ID pushed; CDataDrivenGameWorld::
    // LoadParams; game server only, defined in SR_GameServer\DataDrivenGameWorld.cpp): the
    // world group of the ID (m_mapGameWorldGroup), NULL without one.
    RefGameWorldGroup* FindGameWorldGroup(int nGroupID);
    // SR_GameServer 0x60B640 (group name in eax, reference data in ecx; the same file): the
    // first config row of the group (m_mmapGameWorldGroupConfig) with the value code name
    // ENTER_WORLD_GROUP_COOL_TIME and the type INT32; *pnValue its value (_atoi64, the low
    // DWORD). FALSE without one.
    BOOL GetGroupCoolTime(const std::string* pstrGroup, int* pnValue);
    RefObjCommonRow* PickHunterMonster(DWORD dwKind, int nLevel);
    // SR_GameServer 0x6BC0E0 (key in eax, reference data in ecx; Quest::CGameServer slot 44; game
    // server only, defined in ServerCommon\RefInstanceGenerator.cpp): a random monster of
    // m_mapTrapMonster[strKey] (operator[]: an unknown key gets an empty list), NULL when the
    // list is empty.
    RefObjCommonRow* PickTrapMonster(const std::string& strKey);
    // SR_GameServer 0x6BC3B0 (reference data in eax; key, kind pushed; the quest server's
    // random rows by kind): a random item of the BuildEventItemList lists. Kind 0 takes
    // m_map9CC[key] (NULL when empty); kinds 1 .. 3 take m_map9D8 / m_map9E4 / m_map9F0 and
    // count the key down to the first non-empty list (NULL below key 0); another kind asserts
    // (NULL). The binary's operator[] adds the keys it looks at and asserts on every step for
    // another kind; here the keys are only looked up.
    RefObjCommonRow* PickEventItem(int nKey, BYTE byKind);
    // CRefInstanceGenerator::FindServerEvent: NULL when there is none.
    RefServerEvent* FindServerEvent(DWORD dwID);
    // RefData_FindServerEventReward (0x47d980): NULL when there is none.
    RefServerEventReward* FindServerEventReward(DWORD dwID);
    // CReferenceData::GetShardContentConfigInt32 (0x65b810): appends the value of every
    // _RefShardContentConfig row of the code name whose CodeDesc128 equals strDesc and whose
    // Type is INT32; TRUE when vecValue is not empty afterwards.
    BOOL GetShardContentConfigInt32(const std::string& strCodeName, const std::string& strDesc,
                                    std::vector<int>& vecValue);

    // CReferenceData::ClearCollectionBook (0x50a830): frees the collection book items and
    // themes and empties the three collection book maps.
    void ClearCollectionBook();

    // CRefInstanceGenerator::GetMagicOptGroup (0x4ad9a0): copies the rows of a group; FALSE for
    // an unknown key.
    BOOL GetMagicOptGroup(DWORD dwKey, RefMagicOptGroupVector& vecRow);
    // CRefInstanceGenerator::FindRowInTable (0x4a9830): the row of a registered table with this
    // key (slots 3 and 0x11: the DWORD at +0x30 of the record, slots 0xC..0xE: the first
    // column; any other slot asserts per row). NULL when there is none.
    CDBRecStream* FindRowInTable(unsigned int nSlot, DWORD dwKey);
    // CRefInstanceGenerator::LoadByItemOptLevelTables (0x4ad6b0, slot 0x11): the ability rows
    // (into a map that is dropped afterwards), then the magic option (+0x134) and skill (+0x128)
    // rows by item option level; keys 0 and ~0 are inserted first.
    int LoadByItemOptLevelTables();

    // Game server only (SR_GameServer/GameTriggerAction.cpp; the game server reaches its reference
    // data, 0xD6AA14, through these):
    // sub_68FD20 (reference data in eax, ID pushed; CGameTriggerAction / ...Condition /
    // ...Event slot 5 ...): the _RefTriggerCommon row of the ID, NULL without one.
    RefTriggerCommon* FindTriggerCommon(int nID);
    // sub_68FE60 (trigger ID in eax, reference data in ecx, name pushed; the VARIABLE actions'
    // slot 3, CGameTriggerCondition_VARIABLE_SINGLE::vf05): the variable of the trigger whose
    // CodeName128 equals strName (CompareStringA, system locale, case-sensitive), NULL without
    // one.
    RefTriggerVariable* FindTriggerVariable(int nTriggerID, const std::string& strName);
    // sub_91B900 (reference data in eax, quest ID pushed; SR_GameServer/GameRefDataLookup2.cpp; the
    // quest scripts' reward setup): the reward item groups of the quest (m_mapQuestRewardItems),
    // NULL without an entry.
    RefQuestRewardItemGroupMap* FindQuestRewardItems(DWORD dwQuestID);
    // sub_6BED10 / sub_6BEDB0 (OptLevel in al, RefItemID in ecx, reference data and vecRow
    // pushed; SR_GameServer/GameRefDataLookup2.cpp; GItemEquip's option level bonuses): the rows of
    // the last key not above RefItemID << 32 | OptLevel in m_mapItemOptLevel128 / ...134, copied
    // into vecRow. TRUE; FALSE (assert) only when that key would be the end.
    BOOL FindItemOptLevelRows128(BYTE byOptLevel, DWORD dwRefItemID,
                                 RefItemOptLevelVector& vecRow);
    BOOL FindItemOptLevelRows134(BYTE byOptLevel, DWORD dwRefItemID,
                                 RefItemOptLevelVector& vecRow);
    // 0x620F30 (IDA's j_STL_vector_Xran_181; rank in al, reference data in ecx;
    // SR_GameServer/GameRefDataLookup2.cpp; the siege battle sub_61F580): the battle rank row of a
    // 1-based rank, m_vecSiegeFortressBattleRank[byRank - 1] (checked: out of range throws);
    // NULL for rank 0.
    RefSiegeFortressBattleRank* GetSiegeFortressBattleRank(BYTE byRank);
    // SR_GameServer/SiegeFortressCommon.cpp (reference data in eax, key pushed):
    // sub_620FE0 (CSiegeFortress::vf01, sub_6232C0, sub_6301A0 ...): the dungeon row of the
    // fortress, NULL without one.
    RefSiegeDungeonData* FindSiegeDungeon(DWORD dwFortressID);              // 0x620FE0
    // sub_6279D0 (sub_6232C0, sub_62FE70): the bless buff row, NULL without one.
    RefSiegeBlessBuffData* FindSiegeBlessBuff(DWORD dwBlessID);             // 0x6279D0
    // sub_627780 (sub_626BD0): the fortress has reward rows (an empty map answers FALSE first).
    bool HasSiegeFortressRewards(int nFortressID);                          // 0x627780
    // SR_GameServer/GameTriggerAction.cpp (reference data in eax, ID pushed; CGameTrigger's
    // loaders): the rows of the bound IDs, NULL without one.
    RefTriggerEvent* FindTriggerEvent(int nID);                             // 0x681F30
    RefTriggerCondition* FindTriggerCondition(int nID);                     // 0x681CA0
    RefTriggerAction* FindTriggerAction(int nID);                           // 0x681A10
    // The game server's sub_6BF4D0 (reference data in eax, info in edx;
    // ServerCommon\RefInstanceGenerator.cpp; CMakeStuff_ResolveEquip::CalcResult): the first
    // special item (m_vecSpecialItem, the 3-3-10-4 items) of the grade
    // (RefObjItem::IsGradeItemOf; std::find_if 0x6E26C0), NULL without one.
    RefObjItem* FindGradeItem(const ITEM_GRADE_INFO* pInfo);                // 0x6BF4D0
    // The game server's sub_6BF560 (reference data in ecx, category in ebx; group, value
    // pushed; AlchemyMeritOp::GetMerit / GetItemMerit; formerly the placeholder
    // GameReferenceData_GetAlchemyMerit): the merit row of the value in a copy of the group's
    // map of m_vecGameWorldPosition (the _RefAlchemyMerit rows; the index checked like at()):
    // the row of the value, else the first one above it, else the last one. The float +0x20 of
    // the category, 0 from category 4 on (signed compare). The binary returns it in st0.
    float GetAlchemyMerit(int nCategory, DWORD dwGroup, BYTE byValue);      // 0x6BF560
    // sub_6BBDE0 (level in eax, reference data in ecx; CEDA_ObjSpawner::DecideMonsterToSpawn):
    // a random monster of the level (1 .. 140, asserted) from m_vecMonsterByLevel; NULL when
    // the level has none.
    RefObjCommonRow* PickMonsterByLevel(int nLevel);                        // 0x6BBDE0
    // sub_6BF080 (__stdcall reference data, code name; CBattleArenaInfo::GetGatePosition): the
    // teleport row of the code name (looked up with a copy of its characters up to the first
    // NUL) in m_mapTeleportByCodeName, NULL without one.
    RefTeleportRow* FindTeleportByCodeName(const std::string& strCodeName);  // 0x6BF080

public:
    RefTableVector*             m_pTables;                          // +000
    RefRegionMap                m_mapRegion;                        // +004  slot 3, by ID
    RefLevelVector              m_vecLevel;                         // +010  slot 0
    RefClimateMap               m_mapClimate;                       // +020  slot 1, by ID
    CRefCharGen                 m_RefCharGen;                       // +02C  slot 0x37
    RefObjHashMap               m_hashRefObj;                       // +068  slot 0xB, by ID
    RefObjByCodeNameHashMap     m_hashRefObjByCodeName;             // +090
    RefTeleportMap              m_mapTeleport;                      // +0B8  slot 0x12
    RefTeleportByCodeNameMap    m_mapTeleportByCodeName;            // +0C4
    RefEventZoneMap             m_mapEventZone;                     // +0D0  slot 0x14
    RefEventMap                 m_mapEvent;                         // +0DC  slot 0x54
    RefDefaultQuestMap          m_mapDefaultQuest;                  // +0E8  slot 0x58
    RefGachaItemSetVector       m_vecGachaItemSet;                  // +0F4  slot 0x47
    RefWinLoseRewardMap         m_mapWinLoseReward;                 // +104  slot 0x47
    RefGachaNpcMapMap           m_mapGachaNpcMap;                   // +110  slot 6, by NPC_ID
    RefGachaCodeMap             m_mapGachaCode;                     // +11C  slot 0x46
    RefItemOptLevelMap          m_mapItemOptLevel128;               // +128  slot 0x11 (skills)
    RefItemOptLevelMap          m_mapItemOptLevel134;               // +134  slot 0x11 (magic opts)
    RefSetItemGroupMap          m_mapSetItemGroup;                  // +140  slot 0xA
    RefShopTabMap               m_mapShopTab;                       // +14C  slot 0x27
    RefShopMap                  m_mapShop;                          // +158  slot 0x27
    RefPackageItemMap           m_mapPackageItem;                   // +164  slot 0x27
    RefShopGroupMap             m_mapShopGroup;                     // +170  slot 0x27
    RefShopTabGroupMap          m_mapShopTabGroup;                  // +17C  slot 0x27
    RefShopSlot36Map            m_mapShopSlot36;                    // +188  slot 0x24
    RefShopItemStockPeriodMap   m_mapShopItemStockPeriod;           // +194  slot 0x5B
    RefScrapItemRuleMap         m_mapConditionToBuyScrapItem;       // +1A0  slot 0x27 (0x1D)
    RefScrapItemRuleMap         m_mapRewardPolicyToSellScrapItem;   // +1AC  slot 0x27 (0x1E)
    RefScrapItemRuleMap         m_mapConditionToSellScrapItem;      // +1B8  slot 0x27 (0x1F)
    RefScrapItemRuleMap         m_mapRewardPolicyToBuyScrapItem;    // +1C4  slot 0x27 (0x1C)
    RefMappingShopGroupVector   m_vecMappingShopGroup;              // +1D0  slot 0x27
    RefMappingShopWithTabVector m_vecMappingShopWithTab;            // +1E0  slot 0x27
    RefShopGroupByCodeNameMap   m_mapShopGroupByCodeName;           // +1F0
    RefShopByCodeNameMap        m_mapShopByCodeName;                // +1FC
    RefPackageItemByCodeNameMap m_mapPackageItemByCodeName;         // +208
    RefShopTabByCodeNameMap     m_mapShopTabByCodeName;             // +214
    RefShopTabGroupByCodeNameMap m_mapShopTabGroupByCodeName;       // +220
    std::set<DWORD>             m_set22C;                           // +22C  TODO(type)
    RefTacticsMap               m_mapTactics;                       // +238  slot 0x3A
    RefNestMap                  m_mapNest;                          // +244  slot 0x3B
    RefHiveMap                  m_mapHive;                          // +250  slot 0x38
    RefAISkillMap               m_mmapAISkill;                      // +25C  slot 0x39
    RefMagicOptTables           m_MagicOpt;                         // +268  slots 7, 8, 0x29..0x34
    std::vector<DWORD>          m_vec834;                           // +834  TODO(type)
    std::vector<DWORD>          m_vec844;                           // +844  TODO(type)
    RefMonsterAssignedItemRndDropVector m_vecMonsterAssignedItemRndDrop; // +854  slot 0x36
    RefDropItemGroupMap         m_mapDropItemGroup;                 // +864  slot 0x35
    RefMagicOptGroupMap         m_mapMagicOptGroup;                 // +870  slot 9, by group key
    RefSkillMasteryMap          m_mapSkillMastery;                  // +87C  slot 4
    RefSkillMap                 m_mapSkill;                         // +888  slot 5
    RefSkillByCodeNameMap       m_mapSkillByCodeName;               // +894  slot 5
    RefQuestMap                 m_mapQuest;                         // +8A0  slot 0x3C, by ID
    RefObjBandVector            m_vecThiefMonster;                  // +8AC  3 kinds x 140 levels
    RefObjBandVector            m_vecHunterMonster;                 // +8BC  3 kinds x 140 levels
    RefHWANLevelVector          m_vecHWANLevel;                     // +8CC  slot 0x53
    RefObjByLevelHashMap        m_hashMercenary;                    // +8DC
    RefObjByLevelHashMap        m_hashSiegeGuarder;                 // +904
    RefGameWorldMap             m_mapGameWorld;                     // +92C  slot 0x3D, by ID
    RefGameWorldByCodeNameHashMap m_hashGameWorldByCodeName;        // +938
    RefInstanceWorldRegionVector m_vecInstanceWorldRegion;          // +960  slot 0x3E
    RefInstanceWorldStartPosVector m_vecInstanceWorldStartPos;      // +970  slot 0x3F
    RefRegionBindAssocServerVector m_vecRegionBindAssocServer;      // +980  slot 2
    RefRankingPackets           m_RankingPackets;                   // +990  slots 0x40..0x45
    RefObjListVector            m_vecMonsterByLevel;                // +9B0  140 levels
    RefObjListByCodeNameMap     m_mapTrapMonster;                   // +9C0
    RefObjListByIDMap           m_map9CC;                           // +9CC  TODO(type)
    RefObjListByIDMap           m_map9D8;                           // +9D8  TODO(type)
    RefObjListByIDMap           m_map9E4;                           // +9E4  TODO(type)
    RefObjListByIDMap           m_map9F0;                           // +9F0  TODO(type)
    RefSiegeFortressVector      m_vecSiegeFortress;                 // +9FC  slot 0x48
    RefSiegeFortressGuardMap    m_mmapSiegeFortressGuard;           // +A0C  by FortressID
    RefSiegeFortressItemForgeMap m_mmapSiegeFortressItemForge;      // +A18  by FortressID
    RefSiegeFortressBattleRankVector m_vecSiegeFortressBattleRank;  // +A24
    RefSiegeStructUpgradeVector m_vecSiegeStructUpgrade;            // +A34
    RefSiegeLvlSummonMonsterMap m_mapSiegeLvlSummonMonster;         // +A44  by RefOrgObjID
    RefSiegeFortressRewardsMap  m_mmapSiegeFortressRewards;         // +A50  by FortressID
    RefSiegeBlessBuffMap        m_mapSiegeBlessBuff;                // +A5C  by BlessID
    RefSiegeDungeonMap          m_mapSiegeDungeon;                  // +A68  by FortressID
    RefSiegeQuestMap            m_mmapSiegeQuest;                   // +A74  by QuestType
    RefSiegeQuestRewardMap      m_mmapSiegeQuestReward;             // +A80  by QuestID
    RefOptionalTeleportMap      m_mapOptionalTeleport;              // +A8C  slot 0x59, by ID
    RefShardContentConfigMap    m_mapShardContentConfig;            // +A98  by CodeName128
    RefGameWorldNPCMap          m_mapGameWorldNPC;                  // +AA4  slot 0x5C
    RefObjCharExtraSkillMap     m_mapObjCharExtraSkill;             // +AB0  by RefObjID
    RefGameWorldConfigMap       m_mapGameWorldConfig;               // +ABC  by GroupCodeName128
    RefSpecialItemVector        m_vecSpecialItem;                   // +AC8  CountSpecialItems
    RefGameWorldPositionVector  m_vecGameWorldPosition;             // +AD8  slot 0x5F
    RefServerEventMap           m_mapServerEvent;                   // +AE8  by ID
    RefServerEventRewardMap     m_mapServerEventReward;             // +AF4  by reward ID
    RefServerEventRewardIdMap   m_mmapServerEventRewardID;          // +B00  event ID -> reward ID
    RefRentItemHashMap          m_hashRentItem;                     // +B0C  by the key column
    RefQuestRewardMap           m_mapQuestReward;                   // +B34  by QuestID
    RefQuestRewardItemsMap      m_mapQuestRewardItems;              // +B40  slot 0x65
    RefEventRewardMap           m_mapEventReward;                   // +B4C  slot 0x66
    RefEventRewardItemsMap      m_mapEventRewardItems;              // +B58  slot 0x67
    RefCollectionBookThemeByIDMap m_mapCollectionBookThemeByID;     // +B64  ValidateCollectionBook
    RefCollectionBookThemeMap   m_mapCollectionBookTheme;           // +B70  slot 0x68
    RefCollectionBookItemMap    m_mapCollectionBookItem;            // +B7C  slot 0x69
    RefUIStringMap              m_mmapUIString;                     // +B88  by GroupCodeName128
    RefTriggerBindMap           m_mmapGameWorldBindTriggerCategory; // +B94
    RefTriggerCategoryMap       m_mapTriggerCategory;               // +BA0
    RefTriggerBindMap           m_mmapTriggerCategoryBindTrigger;   // +BAC
    RefTriggerMap               m_mapTrigger;                       // +BB8
    RefTriggerVariableMap       m_mmapTriggerVariable;              // +BC4  by BindTriggerID
    RefTriggerBindMap           m_mmapTriggerBindEvent;             // +BD0
    RefTriggerBindMap           m_mmapTriggerBindCondition;         // +BDC
    RefTriggerBindMap           m_mmapTriggerBindAction;            // +BE8
    RefTriggerCommonMap         m_mapTriggerCommon;                 // +BF4
    RefTriggerEventMap          m_mapTriggerEvent;                  // +C00
    RefTriggerConditionMap      m_mapTriggerCondition;              // +C0C
    RefTriggerActionMap         m_mapTriggerAction;                 // +C18
    RefTriggerConditionParamMap m_mmapTriggerConditionParam;        // +C24  by GroupCodeName128
    RefTriggerActionParamMap    m_mmapTriggerActionParam;           // +C30  by GroupCodeName128
    RefTriggerBindUniqueMap     m_mapGameWorldBindGameWorldGroup;   // +C3C  unique keys (0x4b23e0)
    RefGameWorldGroupMap        m_mapGameWorldGroup;                // +C48
    RefGameWorldGroupConfigMap  m_mmapGameWorldGroupConfig;         // +C54  by GroupCodeName128

public:
    // Former free functions (R4b3): the GS address of the body when it has one copy,
    // else see the comment at the definition (SR_ShardManager address).
    // The lookups by country and code name (CRefInstanceGenerator::Find*): NULL when there is none.
    // 0x49e870
    RefShopGroup* FindShopGroup(const std::string& strCodeName, int nCountry); // GS 0x462880
    // CRefInstanceGenerator::FindEventReward (0x49e150).
    RefEventRewardRow* FindEventReward(DWORD dwID);         // GS 0x51CBB0
    // CRefInstanceGenerator::FindQuestReward (0x49e340).
    RefQuestReward* FindQuestReward(DWORD dwQuestID);       // GS 0x51CD30
    // CRefInstanceGenerator::FindRegionIdByName (0x4a1c80): AssocServer of the first
    // _RefRegionBindAssocServer row whose AreaName equals strName (CompareStringA, user locale, case
    // ignored); 0 when there is none.
    int FindAssocServerByAreaName(const std::string& strName); // GS 0x5FBA80
    // 0x49ef90
    RefShopTabGroup* FindShopTabGroup(const std::string& strCodeName, int nCountry); // GS 0x6B13C0
    // 0x49f2a0
    RefShopTab* FindShopTab(const std::string& strCodeName, int nCountry); // GS 0x6B16D0
    // 0x49fba0
    RefPackageItem* FindPackageItem(const std::string& strCodeName, int nCountry); // GS 0x6B1DA0
    // 0x49fef0
    RefShop* FindShop(const std::string& strCodeName, int nCountry); // GS 0x6B20F0
    // CRefInstanceGenerator::GetDropItemGroup (0x4ad930): copies the rows of a drop item group;
    // FALSE when there is no such group.
    // GS 0x6BEE50
    BOOL GetDropItemGroup(DWORD dwGroupID, std::vector<RefDropItemGroupRow*>& vecRow);
    // CRefInstanceGenerator::FindObjByCodeName (0x4a0980, the name of the analysis): the rent item
    // of a code name (m_hashRentItem), NULL when there is none.
    RefRentItem* FindRentItem(const char* pszCodeName);     // SM address at the definition
#ifdef SR_GAMESERVER
    // The game server's lookups (former GameReferenceData_* free functions; their bodies are in
    // the SR_GameServer files that use them). Rows the port has no type for yet come back as
    // const BYTE*.
    // sub_501AC0 (map in eax, key pushed; GObjPC_COSManager.cpp): the tactics of the ID
    // (m_mapTactics; 1001 the default AI), NULL without one.
    RefTacticsRow* FindTactics(DWORD dwTacticsID);
    RefCollectionBookTheme* FindCollectionBookTheme(const std::string& strName);    // 0x6A0C30
    RefCollectionBookTheme* FindCollectionBookThemeByID(DWORD dwThemeID);           // 0x6A0DD0
    RefCollectionBookItem* FindCollectionBookItem(DWORD dwThemeID, DWORD dwSlot);   // 0x6A0B30
    BOOL IsFortressRequestNPC(DWORD dwFortressID, const std::string& strName);      // 0x63BBC0
    const BYTE* FindItemForge(DWORD dwRefItemID, DWORD dwFortressID);               // 0x63BCA0
    DWORD IsSiegeBlessBuff(DWORD dwRefBuffID);                                      // 0x63C1B0
    // The level row of the level (index level - 1); NULL for a level below 1 or past the end.
    const BYTE* GetLevelData(int nLevel);                                           // 0x411130
    const BYTE* FindObj(DWORD dwRefObjID);                                // rewrite helper
    // The region map (m_mapRegion) as the game server's region view.
    std::map<DWORD, RefRegionData*>& GetRegionMap();                      // rewrite helper
    // The "FLOAT32" / "INT32" value pszName of the parameter group pParams.
    BOOL GetParamFloat(const char* pszName, const BYTE* pParams, float* pfValue);   // 0x4252B0
    BOOL GetParamInt(const char* pszName, const BYTE* pParams, int* pnValue);       // 0x4255F0
    // The "STRING" value pszName of the config group strGroup (m_mapGameWorldConfig).
    BOOL GetParamString(const char* pszName, const std::string& strGroup,
                        std::string& strOut);                                       // 0x4A23D0
    const BYTE* FindWorldRef(DWORD dwWorldID);                                      // 0x4257E0
    const BYTE* Find0D0(DWORD dwID);                                                // 0x425CD0
    const BYTE* FindWorld(WORD wWorldID);                                           // 0x425E30
    DWORD GetWorldRefID(WORD wWorldID);                                             // 0x425E10
    const BYTE* FindObjByCodeName(const std::string& strCodeName);                  // 0x426760
    const BYTE* FindQuestByName(const std::string& strName);                        // 0x4A1D30
    const RefOptionalTeleport* FindOptionalTeleport(DWORD dwID);                    // 0x4A1F00
    const BYTE* FindA34ByName(const std::string& strName);                          // 0x4A2030
    DWORD FindFortressIDOfWorld(const std::string& strWorldCodeName);               // 0x4A21E0
    DWORD_PTR GetObjListValue(const std::string& strCodeName, BYTE byIndex);            // 0x4A25C0
    BOOL HasA0CValue(DWORD dwValue, DWORD dwKey);                                   // 0x4A2B00
    const RefSkill* FindSkillByCodeName(const std::string& strCodeName);            // 0x495690
    // The fortress ID of the code name (compared without case), 0 without one.
    DWORD FindFortressID(const std::string& strCodeName);                           // 0x4883B0
    // The fortress of the ID, NULL when there is none.
    RefSiegeFortress* FindSiegeFortress(int nFortressID);                           // 0x46C3E0
    // The hwan levels (m_vecHWANLevel) as the bonus lists of the game server.
    const std::vector<GOBJ_HWAN_BONUS>* GetHwanBonus(BYTE byLevel);                 // 0x4AC7D0
    BYTE GetHwanLevelCount() const                                        // rewrite helper
    {
        return (BYTE)m_vecHWANLevel.size();
    }
    const BYTE* FindEventZoneByName(const std::string& strName);                    // 0x4CC460
    const RefGachaItemSetRow* RollLoseReward(DWORD dwKey, WORD wRoll);              // 0x4CC5D0
    const RefGachaItemSetRow* FindWinReward(DWORD dwKey, DWORD dwItemKey);          // 0x4CC9D0
    const RefShopGroup* FindShopGroupByNPC(DWORD dwRefObjID);                       // 0x4CCAA0
    // The IDs of the regions of the server index; the count (a vector that is not empty is
    // asserted).
    int GetServerRegions(std::vector<DWORD>* pVec, int nServerIndex);               // 0x533030
    const BYTE* FindAA4ByName(const std::string& strName);                          // 0x5991A0
    const BYTE* FindAA4Record(const std::string& strGroup, const std::string& strName); // 0x5990F0
    const BYTE* PickFortressStruct(WORD wValue, BYTE byMode, DWORD dwFortressID);   // 0x51D260
    const BYTE* FindConfig(const std::string& strName);                             // 0x51D0B0
    // Of the teleports whose region (not 0) is a field region and whose reference object is a
    // structure (TypeID 1-4), the one nearest to the region in region steps (the first of equal
    // ones); NULL when there is none.
    const BYTE* FindNearestStruct(const WORD* pRegion);                             // 0x431590
    // The ID of the quest with the code name, 0 when there is none.
    DWORD FindQuestID(const std::string* pstrCodeName);                             // 0x4F9380
    RefEventRewardItemList* FindEventRewardItems(DWORD dwEventID);                  // 0x930750
#endif
};

#define REF_MEMBER_AT(member, offset) C_ASSERT(FIELD_OFFSET(CReferenceData, member) == offset)
REF_MEMBER_AT(m_mapRegion, 0x004);
REF_MEMBER_AT(m_vecLevel, 0x010);
REF_MEMBER_AT(m_mapClimate, 0x020);
REF_MEMBER_AT(m_RefCharGen, 0x02C);
REF_MEMBER_AT(m_hashRefObj, 0x068);
REF_MEMBER_AT(m_hashRefObjByCodeName, 0x090);
REF_MEMBER_AT(m_mapTeleport, 0x0B8);
REF_MEMBER_AT(m_mapTeleportByCodeName, 0x0C4);
REF_MEMBER_AT(m_mapEventZone, 0x0D0);
REF_MEMBER_AT(m_mapEvent, 0x0DC);
REF_MEMBER_AT(m_mapDefaultQuest, 0x0E8);
REF_MEMBER_AT(m_vecGachaItemSet, 0x0F4);
REF_MEMBER_AT(m_mapWinLoseReward, 0x104);
REF_MEMBER_AT(m_mapGachaNpcMap, 0x110);
REF_MEMBER_AT(m_mapGachaCode, 0x11C);
REF_MEMBER_AT(m_mapItemOptLevel128, 0x128);
REF_MEMBER_AT(m_mapItemOptLevel134, 0x134);
REF_MEMBER_AT(m_mapSetItemGroup, 0x140);
REF_MEMBER_AT(m_mapShopTab, 0x14C);
REF_MEMBER_AT(m_mapShop, 0x158);
REF_MEMBER_AT(m_mapPackageItem, 0x164);
REF_MEMBER_AT(m_mapShopGroup, 0x170);
REF_MEMBER_AT(m_mapShopTabGroup, 0x17C);
REF_MEMBER_AT(m_mapShopSlot36, 0x188);
REF_MEMBER_AT(m_mapShopItemStockPeriod, 0x194);
REF_MEMBER_AT(m_mapConditionToBuyScrapItem, 0x1A0);
REF_MEMBER_AT(m_mapRewardPolicyToSellScrapItem, 0x1AC);
REF_MEMBER_AT(m_mapConditionToSellScrapItem, 0x1B8);
REF_MEMBER_AT(m_mapRewardPolicyToBuyScrapItem, 0x1C4);
REF_MEMBER_AT(m_vecMappingShopGroup, 0x1D0);
REF_MEMBER_AT(m_vecMappingShopWithTab, 0x1E0);
REF_MEMBER_AT(m_mapShopGroupByCodeName, 0x1F0);
REF_MEMBER_AT(m_mapShopByCodeName, 0x1FC);
REF_MEMBER_AT(m_mapPackageItemByCodeName, 0x208);
REF_MEMBER_AT(m_mapShopTabByCodeName, 0x214);
REF_MEMBER_AT(m_mapShopTabGroupByCodeName, 0x220);
REF_MEMBER_AT(m_set22C, 0x22C);
REF_MEMBER_AT(m_mapTactics, 0x238);
REF_MEMBER_AT(m_mapNest, 0x244);
REF_MEMBER_AT(m_mapHive, 0x250);
REF_MEMBER_AT(m_mmapAISkill, 0x25C);
REF_MEMBER_AT(m_MagicOpt, 0x268);
REF_MEMBER_AT(m_vec834, 0x834);
REF_MEMBER_AT(m_vec844, 0x844);
REF_MEMBER_AT(m_vecMonsterAssignedItemRndDrop, 0x854);
REF_MEMBER_AT(m_mapDropItemGroup, 0x864);
REF_MEMBER_AT(m_mapMagicOptGroup, 0x870);
REF_MEMBER_AT(m_mapSkillMastery, 0x87C);
REF_MEMBER_AT(m_mapSkill, 0x888);
REF_MEMBER_AT(m_mapSkillByCodeName, 0x894);
REF_MEMBER_AT(m_mapQuest, 0x8A0);
REF_MEMBER_AT(m_vecThiefMonster, 0x8AC);
REF_MEMBER_AT(m_vecHunterMonster, 0x8BC);
REF_MEMBER_AT(m_vecHWANLevel, 0x8CC);
REF_MEMBER_AT(m_hashMercenary, 0x8DC);
REF_MEMBER_AT(m_hashSiegeGuarder, 0x904);
REF_MEMBER_AT(m_mapGameWorld, 0x92C);
REF_MEMBER_AT(m_hashGameWorldByCodeName, 0x938);
REF_MEMBER_AT(m_vecInstanceWorldRegion, 0x960);
REF_MEMBER_AT(m_vecInstanceWorldStartPos, 0x970);
REF_MEMBER_AT(m_vecRegionBindAssocServer, 0x980);
REF_MEMBER_AT(m_RankingPackets, 0x990);
REF_MEMBER_AT(m_vecMonsterByLevel, 0x9B0);
REF_MEMBER_AT(m_mapTrapMonster, 0x9C0);
REF_MEMBER_AT(m_map9CC, 0x9CC);
REF_MEMBER_AT(m_map9D8, 0x9D8);
REF_MEMBER_AT(m_map9E4, 0x9E4);
REF_MEMBER_AT(m_map9F0, 0x9F0);
REF_MEMBER_AT(m_vecSiegeFortress, 0x9FC);
REF_MEMBER_AT(m_mmapSiegeFortressGuard, 0xA0C);
REF_MEMBER_AT(m_mmapSiegeFortressItemForge, 0xA18);
REF_MEMBER_AT(m_vecSiegeFortressBattleRank, 0xA24);
REF_MEMBER_AT(m_vecSiegeStructUpgrade, 0xA34);
REF_MEMBER_AT(m_mapSiegeLvlSummonMonster, 0xA44);
REF_MEMBER_AT(m_mmapSiegeFortressRewards, 0xA50);
REF_MEMBER_AT(m_mapSiegeBlessBuff, 0xA5C);
REF_MEMBER_AT(m_mapSiegeDungeon, 0xA68);
REF_MEMBER_AT(m_mmapSiegeQuest, 0xA74);
REF_MEMBER_AT(m_mmapSiegeQuestReward, 0xA80);
REF_MEMBER_AT(m_mapOptionalTeleport, 0xA8C);
REF_MEMBER_AT(m_mapShardContentConfig, 0xA98);
REF_MEMBER_AT(m_mapGameWorldNPC, 0xAA4);
REF_MEMBER_AT(m_mapObjCharExtraSkill, 0xAB0);
REF_MEMBER_AT(m_mapGameWorldConfig, 0xABC);
REF_MEMBER_AT(m_vecSpecialItem, 0xAC8);
REF_MEMBER_AT(m_vecGameWorldPosition, 0xAD8);
REF_MEMBER_AT(m_mapServerEvent, 0xAE8);
REF_MEMBER_AT(m_mapServerEventReward, 0xAF4);
REF_MEMBER_AT(m_mmapServerEventRewardID, 0xB00);
REF_MEMBER_AT(m_hashRentItem, 0xB0C);
REF_MEMBER_AT(m_mapQuestReward, 0xB34);
REF_MEMBER_AT(m_mapQuestRewardItems, 0xB40);
REF_MEMBER_AT(m_mapEventReward, 0xB4C);
REF_MEMBER_AT(m_mapEventRewardItems, 0xB58);
REF_MEMBER_AT(m_mapCollectionBookThemeByID, 0xB64);
REF_MEMBER_AT(m_mapCollectionBookTheme, 0xB70);
REF_MEMBER_AT(m_mapCollectionBookItem, 0xB7C);
REF_MEMBER_AT(m_mmapUIString, 0xB88);
REF_MEMBER_AT(m_mmapGameWorldBindTriggerCategory, 0xB94);
REF_MEMBER_AT(m_mapTriggerCategory, 0xBA0);
REF_MEMBER_AT(m_mmapTriggerCategoryBindTrigger, 0xBAC);
REF_MEMBER_AT(m_mapTrigger, 0xBB8);
REF_MEMBER_AT(m_mmapTriggerVariable, 0xBC4);
REF_MEMBER_AT(m_mmapTriggerBindEvent, 0xBD0);
REF_MEMBER_AT(m_mmapTriggerBindCondition, 0xBDC);
REF_MEMBER_AT(m_mmapTriggerBindAction, 0xBE8);
REF_MEMBER_AT(m_mapTriggerCommon, 0xBF4);
REF_MEMBER_AT(m_mapTriggerEvent, 0xC00);
REF_MEMBER_AT(m_mapTriggerCondition, 0xC0C);
REF_MEMBER_AT(m_mapTriggerAction, 0xC18);
REF_MEMBER_AT(m_mmapTriggerConditionParam, 0xC24);
REF_MEMBER_AT(m_mmapTriggerActionParam, 0xC30);
REF_MEMBER_AT(m_mapGameWorldBindGameWorldGroup, 0xC3C);
REF_MEMBER_AT(m_mapGameWorldGroup, 0xC48);
REF_MEMBER_AT(m_mmapGameWorldGroupConfig, 0xC54);
#undef REF_MEMBER_AT
C_ASSERT(sizeof(CReferenceData) == 0xC60);

// dword_8a8944.
extern CReferenceData* g_pReferenceData;

// ---------------------------------------------------------------------------------------------
// Object type helpers and lookups

// TypeID of an object (WORD at RefObjCommon +0x80): bits 2-4 TID1, 5-6 TID2, 7-10 TID3, 11-15
// TID4. Weapons are TID1 3, TID2 1, TID3 6.
BOOL RefItem_IsStaffWeaponType(const WORD& wTypeID);         // 0x42dd90  TID4 10, 11, 15
BOOL RefItem_IsSwordWeaponType(const WORD& wTypeID);         // 0x42dde0  TID4 2, 3, 7, 8
BOOL RefObj_TypeIdIsClass0C(const WORD& wTypeID);            // 0x42e260  TID1 3
// RefObj_PackTypeID (0x42e1f0): six WORDs into the bit fields of one DWORD (bits 0-5: the
// first - 16, then 6-9, 10-14, 15-19, 20-25 and 26-31).
void RefObj_PackTypeID(DWORD& dwPacked, const WORD* pawValue);

// RefData_GetObjectCodeName (0x486550): CodeName128 of an object, "Unknown Object" for an
// unknown id.
const char* RefData_GetObjectCodeName(int nRefObjID);

// RefData_GetRegionName (0x486590): name of a region, "Unknown Region" for an unknown id.
const char* RefData_GetRegionName(WORD wRegionID);

#ifdef SR_GAMESERVER
// ---------------------------------------------------------------------------------------------
// CGlobalDB (vftable 0xB09020, 1 slot, 8 bytes; a CSingletonT-style singleton of the game
// server): the static object 0xD16C4C, g_pGlobalDB 0xD6AA08. Its constructor is the dynamic
// initializer sub_6A2790 (chunk 96: asserts that there is no object yet, sets g_pGlobalDB, the
// DWORD +4 0); the destructor sub_6A2820 (scalar deleting 0x6A2800, chunk 111) clears
// g_pGlobalDB. No other member is known yet.
class CGlobalDB : public CSingletonT<CGlobalDB>
{
public:
    CGlobalDB();                                                            // 0x6A2790
    virtual ~CGlobalDB();                                                   // 0 (0x6A2820)

public:
    DWORD   m_dw04;     // +04
};

C_ASSERT(sizeof(CGlobalDB) == 8);

extern CGlobalDB  g_GlobalDB;       // 0xD16C4C
#define g_pGlobalDB (CSingletonT<CGlobalDB>::ms_pInstance)
#endif
