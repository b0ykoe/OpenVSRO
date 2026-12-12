#pragma once

#include <winsock2.h>
#include <windows.h>
#include <sqltypes.h>                           // TIMESTAMP_STRUCT

#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "ServerCommon/GameWorldCommon.h"       // sGameWorldCreateParam

class AQ_Siege;

struct CharData;

class CDBRecord;

class CGObj;

class CGObjChar;

class CByteStream;
class CGObjPC;

class CGObjSiegeObject;

class CGObjSiegeStruct;

struct SiegeFortressStruct;

class CGuild;

class CInstanceSiegeFortress;

class CInstanceSiegeFortressBattleRecord;

class CInstanceSiegeFortressItemForge;

class CInstanceSiegeFortressObject;
class CInstanceSiegeFortressStruct;

class CInstanceSiegeFortressRequest;

class CInstanceSiegeFortressStoneState;

class CMsg;

class CMsgStream;

struct RefSiegeFortress;

// SiegeFortress.h: the siege fortresses of the game server. CSiegeFortressCommon holds the
// record of a fortress and its sub records (requests, item forges, battle records, stone
// states), CSiegeFortress adds the game server's part (structures, guards, the dungeon), and
// CSiegeFortressMgr (the singleton at 0xD158C8, pointer g_pSiegeFortressMgr 0xD6A9EC) owns the
// fortresses by FortressID.
//
// Members marked with a chunk number have no body yet; their chunk ports them.

// ---------------------------------------------------------------------------------------------
// The sub records of a fortress (0x0C bytes each): vftable, the record (+4), the in-use byte of
// the pool block (+8). Their vf00 sends the block back to its pool (a block that is not in use
// is logged "why do you about to delete already deleted !!! [%s]" and asserted). Each class
// has a pool (CChunkAllocatorST, no init function, 500 per block, named after the class; the
// dynamic initializers sub_62A930 / sub_62ABB0 / sub_62AE30 / sub_62B0B0) and a New function
// (sub_627C00 / sub_627EA0 / sub_6283C0 / sub_628720): a block of the pool, the in-use byte set.

class SiegeFortressSubRecord
{
public:
    // The pool block constructors of the four classes (__thiscall, eax = this: the vftable, the
    // record NULL; the in-use byte is the pool's): 0x627B60 SiegeFortressRequest, 0x627BA0
    // SiegeFortressItemForge, 0x627BC0 SiegeFortressBattleRecord, 0x627BE0
    // SiegeFortressStoneState (IDA starts the last two 4 / 8 bytes late: sub_627BC4,
    // sub_627BE8).
    SiegeFortressSubRecord() : m_pRecord(NULL) {}

    virtual void Release() = 0;                                             // 0

    // sub_627CB0 (sub record in edi, record in esi; the loaders, Initialize_18): the record
    // (asserted when NULL, then taken anyway). 1.
    BOOL SetRecord(CDBRecord* pRecord);

    // sub_628700 (sub record in esi; AQ_Siege ITEM_FORGE_UPDATE, BATTLE_RECORD_UPDATE,
    // STONE_STATE_UPDATE; one folded function for the three classes): the update statement of
    // the record (CDBRecord::BuildUpdate with -1; the record asserted).
    BOOL BuildUpdate(std::string* pstrQuery);

    // The body of the ResetForPool functions (sub record in edi; the Release slots and the
    // FreePtr functions): a record goes back to instance table nTable when the shard database
    // exists, and the pointer becomes NULL either way.
    void ReleaseRecord(unsigned int nTable);

    CDBRecord*          m_pRecord;          // +04
    BYTE                m_bInUse;           // +08
};

C_ASSERT(sizeof(SiegeFortressSubRecord) == 0x0C);

// SiegeFortressRequest (vftable 0xB042B8; pool sub_627C00 / sub_62AAB0): a guild's request for
// the fortress war (record CInstanceSiegeFortressRequest).
struct SiegeFortressRequest : public SiegeFortressSubRecord
{
public:
    // vf00 (0x627C40): PoolObject_Release (the double release logged and asserted).
    virtual void Release();                                                 // 0 (0x627C40)

    CInstanceSiegeFortressRequest* GetRecord() const
    {
        return (CInstanceSiegeFortressRequest*)m_pRecord;
    }

    // sub_627C80 (sub record in edi): the record back to instance table 0x28.
    void ResetForPool();                                                    // 0x627C80
    // sub_627C10 (pointer in esi; sub_61E7E0, the ADD / REMOVE answers, ClearRequests): an
    // entry in use is reset and goes back to the pool; the pointer is NULL in any case.
    static void FreePtr(SiegeFortressRequest*& pRequest);                   // 0x627C10
    // sub_627C00
    static SiegeFortressRequest* New();
    // 0xD15628
    static CChunkAllocatorST<SiegeFortressRequest> s_Pool;

    // sub_61C9D0 (sub record in esi; sub_6232C0): the RequestType of the record (asserted). The
    // same code is folded for the low byte of other record fields at +0x20.
    BYTE GetRequestType();                                                  // 0x61C9D0
    // sub_627CD0 (sub record in esi; query, CharID pushed): the _SiegeFortressRequestSiege call
    // with the CharID, FortressID, RequestType and the request fee (the RequestGold of the
    // reference fortress for type 0, else 0). 0 (asserted) when it does not fit. The record is
    // asserted before each read.
    BOOL BuildAdd(std::string* pstrQuery, DWORD dwCharID);
    // DB_Delete_SiegeFortressRequest (0x627DE0, query in ebx, sub record in esi): DELETE by
    // FortressID and GuildID. The builders write the statement into pstrQuery; 0 (asserted)
    // when it does not fit; a missing record is asserted, then read anyway.
    BOOL BuildRemove(std::string* pstrQuery);
};

// SiegeFortressItemForge (vftable 0xB042C0; pool sub_627EA0 / sub_62AD30).
struct SiegeFortressItemForge : public SiegeFortressSubRecord
{
public:
    virtual void Release();                                                 // 0 (0x627EE0)

    CInstanceSiegeFortressItemForge* GetRecord() const
    {
        return (CInstanceSiegeFortressItemForge*)m_pRecord;
    }

    // sub_627F20: the record back to instance table 0x27.
    void ResetForPool();                                                    // 0x627F20
    // sub_627EB0 (pointer in esi): as SiegeFortressRequest::FreePtr.
    static void FreePtr(SiegeFortressItemForge*& pForge);                   // 0x627EB0

    // sub_627EA0
    static SiegeFortressItemForge* New();
    // 0xD156E8
    static CChunkAllocatorST<SiegeFortressItemForge> s_Pool;

    // sub_61CA30 (sub record in esi; sub_633170, sub_6333C0): the Finished byte of the record
    // (asserted).
    BYTE GetFinished();                                                     // 0x61CA30
    // sub_61CA50 (sub record in esi; sub_6232C0): the address of the record's FinishDate (the
    // record asserted, then read anyway).
    TIMESTAMP_STRUCT* GetFinishDate();                                      // 0x61CA50

    // sub_627FF0 (sub record in edi, count in si; sub_6232C0): 0 when the Amount (unsigned
    // WORD) is below the count, else the Amount loses the count (column setter) and 1.
    BOOL TakeAmount(WORD wCount);                                           // 0x627FF0
    // sub_627F50 (sub record in edi; CSiegeFortress::CheckItemForges): FALSE when the record is
    // Finished already or its FinishDate is still ahead; else Finished becomes 1 (column
    // setter) and TRUE. The record is asserted before each read.
    BOOL CheckFinished();                                                   // 0x627F50

    // DB_Insert_SiegeFortressItemForge (0x628040, sub record in ecx, query in edx): INSERT with
    // the start and finish dates (the finish date is formatted into pstrQuery first).
    BOOL BuildAdd(std::string* pstrQuery);
    // DB_Delete_SiegeFortressItemForge (0x628230, query in ebx, sub record in esi): DELETE by
    // FortressID and ItemRefID.
    BOOL BuildRemove(std::string* pstrQuery);
    // sub_6282F0 (query in ebx, sub record in esi; CharID, WORD pushed): the
    // _SiegeFortressCollectForgedItem call with four output parameters.
    BOOL BuildCollect(std::string* pstrQuery, DWORD dwCharID, WORD wValue);
};

// SiegeFortressBattleRecord (vftable 0xB042C8; pool sub_6283C0 / sub_62AFB0).
struct SiegeFortressBattleRecord : public SiegeFortressSubRecord
{
public:
    virtual void Release();                                                 // 0 (0x628400)

    CInstanceSiegeFortressBattleRecord* GetRecord() const
    {
        return (CInstanceSiegeFortressBattleRecord*)m_pRecord;
    }

    // sub_628440: the record back to instance table 0x29.
    void ResetForPool();                                                    // 0x628440
    // sub_6283D0 (pointer in esi): as SiegeFortressRequest::FreePtr.
    static void FreePtr(SiegeFortressBattleRecord*& pBattle);               // 0x6283D0

    // sub_6283C0
    static SiegeFortressBattleRecord* New();
    // 0xD15748
    static CChunkAllocatorST<SiegeFortressBattleRecord> s_Pool;

    // DB_Insert_SiegeFortressBattleRecord (0x628470, sub record in ecx): INSERT with the
    // RankUpDate.
    BOOL BuildAdd(std::string* pstrQuery);
    // sub_61CA70 (rank in bl, sub record in edi; sub_61F580): CurRank, then RankUpDate (now;
    // the timestamp setter sub_621160), both column group 3. Asserted without the record.
    void SetRank(BYTE byRank);
    // DB_Delete_SiegeFortressBattleRecord (0x628640, query in ebx, sub record in esi): DELETE
    // by FortressID and CharID.
    BOOL BuildRemove(std::string* pstrQuery);
};

// SiegeFortressStoneState (vftable 0xB042D0; pool sub_628720 / sub_62B230).
struct SiegeFortressStoneState : public SiegeFortressSubRecord
{
public:
    virtual void Release();                                                 // 0 (0x628760)

    CInstanceSiegeFortressStoneState* GetRecord() const
    {
        return (CInstanceSiegeFortressStoneState*)m_pRecord;
    }

    // sub_6287A0: the record back to instance table 0x2B.
    void ResetForPool();                                                    // 0x6287A0
    // sub_628730 (pointer in esi): as SiegeFortressRequest::FreePtr.
    static void FreePtr(SiegeFortressStoneState*& pStoneState);             // 0x628730

    // sub_628720
    static SiegeFortressStoneState* New();
    // 0xD157A8
    static CChunkAllocatorST<SiegeFortressStoneState> s_Pool;

    // sub_62DEA0 (sub record in esi, damage pushed; sub_6352C0): AccumulateDamage plus the damage
    // (column setter, dirty group 2). The record is asserted (twice when it is missing).
    void AddDamage(int nDamage);
    // DB_Insert_SiegeFortressStoneState (0x6287D0, sub record in esi): INSERT.
    BOOL BuildAdd(std::string* pstrQuery);
    // DB_Delete_SiegeFortressStoneState (0x628890, query in ebx, sub record in esi): DELETE by
    // FortressID and GuildID.
    BOOL BuildRemove(std::string* pstrQuery);
};

// ---------------------------------------------------------------------------------------------
// CSiegeFortressCommon (vftable 0xB042D8, 4 slots, 0x78 bytes): ctor sub_628950, dtor
// CSiegeFortressCommon::dtor (0x628AE0: Clear, the record back to the connection pool 0x25 of
// dword_D6AA18, the containers).

class CSiegeFortressCommon
{
public:
    typedef std::map<DWORD, CGObjSiegeObject*> ObjectMap;
    typedef std::map<DWORD, CGObjSiegeStruct*> StructMap;
    typedef std::list<SiegeFortressItemForge*> ItemForgeList;
    typedef std::map<DWORD, SiegeFortressRequest*> RequestMap;
    typedef std::map<DWORD, SiegeFortressBattleRecord*> BattleRecordMap;
    typedef std::list<SiegeFortressStoneState*> StoneStateList;

    // sub_628950 (__stdcall): no record, the DWORD +0x0C 1, the containers empty.
    CSiegeFortressCommon();
    // CSiegeFortressCommon::dtor (0x628AE0; deleting 0x628A20): Clear (not through the vftable),
    // the record back to instance table 0x25 when the shard database exists (the record is
    // cleared either way), then the containers.
    virtual ~CSiegeFortressCommon();                                        // 0
    // vf01 (0x62A450): takes the record (asserted: no record yet and one given); a record
    // without CreatedDungeonTime gets the local time. 1, 0 after the assert.
    virtual int SetRecord(CInstanceSiegeFortress* pRecord);                 // 1
    // vf02 (0x62A4A0): the loaders LoadObjects, LoadItemForges, LoadRequests, LoadStructs,
    // LoadBattleRecords and LoadStoneStates (FALSE at the first that fails), then "At
    // initialize Server, Loading Siege data :: CurrentTax = %I64d" (0x2000001). TRUE.
    virtual BOOL Load();                                                    // 2
    // vf03 (0x628E90): while the shard database exists: AssertList48Empty, ClearItemForges,
    // ClearRequests, AssertList54Empty, ClearBattleRecords, ClearStoneStates.
    virtual void Clear();                                                   // 3
    // sub_628C20 / sub_628E00 (fortress in eax; Clear, sub_6232C0 kinds 29 / 30): every item
    // forge / stone state goes back to its pool (FreePtr of a copy), then the list is emptied.
    void ClearItemForges();                                                 // 0x628C20
    void ClearStoneStates();                                                // 0x628E00
    // sub_628CA0 / sub_628D50 (fortress in eax; Clear, the siege end of the shard manager, the
    // siege world): the same for the requests / battle records, then the map is emptied.
    void ClearRequests();                                                   // 0x628CA0
    void ClearBattleRecords();                                              // 0x628D50
    // sub_62A220 (fortress in eax, forge pushed; sub_6232C0 kinds 13 / 15): the forge leaves
    // m_listItemForge and goes back to its pool; nothing when it is not in the list.
    void RemoveItemForge(SiegeFortressItemForge* pForge);                   // 0x62A220
    BOOL HasRequests() const { return !m_mapRequest.empty(); }

    CInstanceSiegeFortress* GetRecord() const { return m_pRecord; }
    // The DWORD +0x0C (IDA's CGObjPC::GetField_0xC): set while the gate of the fortress may not
    // be attacked (0x3040).
    DWORD GetDword0C() const { return m_dw0C; }
    // The WORD +0x10 (sub_6353A0 reads it through the manager).
    WORD GetWord10() const { return m_w10; }

    // sub_62A270 (fortress in eax, guild ID pushed; Initialize_8, sub_5C3380, sub_61D3D0,
    // sub_61D540): the request of the guild (map +0x3C), NULL without one.
    SiegeFortressRequest* FindRequest(DWORD dwGuildID);
    // sub_628C10 / sub_628E80 (fortress in eax; Clear): m_list48 / m_list54 is asserted to be
    // empty.
    void AssertList48Empty();                                               // 0x628C10
    void AssertList54Empty();                                               // 0x628E80
    // The loaders of Load (__thiscall): the records of the instance table whose FortressID is
    // the record's ("WHERE FortressID = %d", SelectWhere on connection 6). FALSE (asserted) when
    // the condition does not fit, without the table, or when the select fails (the records read
    // go back to the table). Then per record:
    // sub_628EE0 (table 0x26, _SiegeFortressObject): the record into m_list48;
    // sub_629100 (0x27): a new SiegeFortressItemForge (asserted when NULL) into m_listItemForge;
    // sub_629340 (0x28): a new SiegeFortressRequest into m_mapRequest by its GuildID;
    // sub_629590 (0x29): a new SiegeFortressBattleRecord into m_mapBattleRecord by its CharID;
    // sub_6297E0 (0x2B): a new SiegeFortressStoneState into m_listStoneState;
    // sub_629A40 (0x2A, _SiegeFortressStruct; CSiegeFortressCommon::vf02, sub_6232C0): the
    // record into m_list54.
    // The map loaders return FALSE (asserted) when SetRecord fails (it does not) and free a row
    // whose key is in the map already. TRUE.
    BOOL LoadObjects();                                                     // 0x628EE0
    BOOL LoadItemForges();                                                  // 0x629100
    BOOL LoadRequests();                                                    // 0x629340
    BOOL LoadBattleRecords();                                               // 0x629590
    BOOL LoadStoneStates();                                                 // 0x6297E0
    BOOL LoadStructs();                                                     // 0x629A40
    // sub_629C60 (__stdcall fortress; CGameWorldMgr::OnMsgBC10 for a siege world): the object
    // records of m_list48 become guards / barricades (m_mapObject by ID) at their own place,
    // the structure records of m_list54 structures (m_mapStruct by RefEventStructID) at the
    // place of their spot (map +0xD0 of the reference data); every record leaves its list. A
    // place without a cell skips the record (a structure is logged). A missing reference
    // object / spot / AI is asserted and 0; a failed spawn is asserted, its record goes back to
    // its table and 0. Then SetDword0C, and the DWORD +0x0C 0 again without a type 2 structure
    // whose State has bit 0 clear. 1.
    int SpawnObjects();                                                     // 0x629C60
    // sub_62A330 (fortress in eax, guild ID pushed; sub_6352C0): the stone state of the guild
    // (the record asserted, then read), NULL without one.
    SiegeFortressStoneState* FindStoneState(DWORD dwGuildID);              // 0x62A330
    // sub_62A640 (fortress in eax, guild ID pushed; sub_6352C0): the AccumulateDamage of the
    // stone state of the guild, 0 without one.
    int GetStoneStateDamage(DWORD dwGuildID);                               // 0x62A640
    // sub_62A3F0 (fortress in eax, spot ID pushed): the structure of the RefEventStructID
    // (m_mapStruct), NULL without one.
    CGObj* FindStruct(DWORD dwSpotID);
    // sub_62A390 (fortress in eax, object ID pushed; Initialize_14, sub_635130): the siege
    // object of the ID (m_mapObject; a checked find), NULL without one.
    CGObjSiegeObject* FindObject(DWORD dwObjectID);                         // 0x62A390
    // sub_62A520 (fortress in eax): the _RefSiegeFortress row of the record's FortressID; NULL
    // without a record (the reference data asserted).
    const RefSiegeFortress* GetRef();
    // sub_620310 (fortress in esi, mask pushed): the bits of the mask in the record's NPCHired
    // (record asserted, then read).
    int TestNPCHired(BYTE byMask);                                          // 0x620310
    // sub_620330 (__stdcall fortress, guild ID): the guild has a request (m_mapRequest; a
    // request without its record asserts and reads it) or owns the fortress (GuildID).
    BOOL IsSiegeGuild(DWORD dwGuildID);                                     // 0x620330
    // sub_62A550 (fortress in esi; GObj_AddFortressTax, sub_6232C0): the record's Tax plus the
    // amount, at least 0, through the column setter (record asserted).
    void AddTaxIncome(__int64 nAmount);
    // sub_62A5B0 (fortress in eax; sub_61F260): the GuildID of the stone state with the highest
    // AccumulateDamage (unsigned, the first one on a tie), 0 without one.
    DWORD GetTopDamageGuildID();                                            // 0x62A5B0
    // sub_62A6B0 (fortress in eax; sub_61F130, sub_6232C0, sub_629C60): the number of
    // structures whose slot 250 (IsSiegeStructType2) is set and whose State has bit 0 clear.
    BYTE CountType2StructsStateBit0Clear();                                 // 0x62A6B0
    // sub_62A740 (fortress in eax): sets the DWORD +0x0C to 1. eax: this.
    CSiegeFortressCommon* SetDword0C();
    // sub_62A750 (fortress in eax): the first structure whose slot 249 (IsSiegeStructType1) is
    // set, NULL without one.
    CGObjSiegeStruct* FindStructType1();
    // sub_61DAC0 (fortress in eax, flag pushed; CSiegeFortress::CheckItemForges): the first item
    // forge whose item (by ItemRefID) is (bTypeMatch) or is not (!bTypeMatch) of the TypeID
    // 3-3-3-2 without the bionic bit; NULL without one. More than two forges are asserted; a
    // forge of an unknown item is skipped.
    SiegeFortressItemForge* FindItemForge(BOOL bTypeMatch);                 // 0x61DAC0
    // sub_62A2D0 (fortress in eax, CharID pushed; sub_6204E0): the battle record of the
    // character (m_mapBattleRecord), NULL without one.
    SiegeFortressBattleRecord* FindBattleRecord(DWORD dwCharID);            // 0x62A2D0

    // Getters of the record (fortress in esi; the record asserted, then read anyway). Most
    // are COMDAT-folded with the getters of other records at the same offset.
    // sub_627B80 (CSiegeFortress::vf01, DB_Update_SiegeFortress_2, sub_6232C0 ...): FortressID.
    DWORD GetFortressID();                                                  // 0x627B80
    // sub_61C9F0 (DB_Update_SiegeFortress_2, sub_61D3D0, sub_6232C0 ...): GuildID.
    DWORD GetGuildID();                                                     // 0x61C9F0
    // sub_61CA10 (sub_62F640, sub_6232C0 ...): TaxRatio.
    WORD GetTaxRatio();                                                     // 0x61CA10
    // sub_61CB00 (sub_620090, sub_6232C0, sub_632100): NPCHired.
    BYTE GetNPCHired();                                                     // 0x61CB00
    // sub_61CAE0 (sub_6232C0, sub_62A4F1): Tax.
    __int64 GetTax();                                                       // 0x61CAE0
    // sub_5C32B0 (sub_6232C0; linked inside GuildCommon.obj): TempGuildID.
    DWORD GetTempGuildID();                                                 // 0x5C32B0
    // Column setters of the record (fortress in edi, value in si / esi / bl; sub_6232C0,
    // Initialize_5): the record asserted, then the column setter (dirty group of the column).
    void UpdateTaxRatio(short nTaxRatio);                                   // 0x61CB20
    void UpdateGuildID(DWORD dwGuildID);                                    // 0x61CB60
    void UpdateTempGuildID(DWORD dwTempGuildID);                            // 0x6211E0
    void UpdateNPCHired(BYTE byNPCHired);                                   // 0x623240
    // CGameWorldMgr::Initialize writes the world ID (+10) and the server index (+14) of the
    // fortress of a siege world directly.
    void SetWorldAndServer(WORD wWorldID, DWORD dwServerIndex)
    {
        m_w10 = wWorldID;
        m_dwServerIndex = dwServerIndex;
    }

protected:
    CInstanceSiegeFortress* m_pRecord;      // +04
    DWORD               m_dw08;             // +08
    DWORD               m_dw0C;             // +0C 1
    WORD                m_w10;              // +10
    WORD                m_w12;              // +12 not initialised
    DWORD               m_dwServerIndex;    // +14 the game server index (not initialised)
    ObjectMap           m_mapObject;        // +18 the guards / barricades (sub_620450 / sub_6203E0)
    StructMap           m_mapStruct;        // +24 by RefEventStructID (size +0x2C)
    ItemForgeList       m_listItemForge;    // +30
    RequestMap          m_mapRequest;       // +3C by guild ID
    std::list<CInstanceSiegeFortressObject*> m_list48; // +48 the object records (LoadObjects)
    std::list<CInstanceSiegeFortressStruct*> m_list54; // +54 the structure records (LoadStructs),
                                                       //     asserted empty by Clear
    BattleRecordMap     m_mapBattleRecord;  // +60
    StoneStateList      m_listStoneState;   // +6C
};

C_ASSERT(sizeof(CSiegeFortressCommon) == 0x78);

// ---------------------------------------------------------------------------------------------
// The dungeon parameters of a fortress (CSiegeFortress +0xBC, 0x44 bytes). The destructor
// (sub_62DF70: the parameter block) is the compiler's.

struct SiegeFortressDungeon
{
    // sub_62DEF0 (__thiscall on the DWORD, the object and the position pushed): WORD 0, the
    // DWORD, the position, an empty sGameWorldCreateParam, two zero bytes.
    SiegeFortressDungeon(const DWORD* pdwValue, const Vector3* pPos);

    WORD                    m_w00;          // +00
    DWORD                   m_dw04;         // +04 the world key of the open dungeon (OnDungeonCreated)
    Vector3                 m_vPos;         // +08
    sGameWorldCreateParam   m_Param;        // +14
    BYTE                    m_by40;         // +40 the dungeon is open (cleared by CloseDungeon)
    BYTE                    m_by41;         // +41 cleared by CloseDungeon on this server
};

C_ASSERT(FIELD_OFFSET(SiegeFortressDungeon, m_Param) == 0x14);

C_ASSERT(sizeof(SiegeFortressDungeon) == 0x44);

// ---------------------------------------------------------------------------------------------
// CSiegeFortress (vftable 0xB04520, 6 slots, 0x100 bytes: operator new in sub_62E680).

class CSiegeFortress : public CSiegeFortressCommon
{
public:
    // CSiegeFortress::ctor (0x62DFC0): the gate point 0, the tax income 0, the maps and the
    // text empty, the dungeon with the value 0 and the position (0, 0, 0).
    CSiegeFortress();
    // CSiegeFortress::dtor (0x62E0A0; deleting 0x62E290): the members, then the base.
    virtual ~CSiegeFortress();                                              // 0
    // vf01 (0x61CBC0): NULL is asserted and logged; the base takes the record. Then the dungeon
    // of the fortress (_RefSiegeDungeon, asserted without one) and its world reference give the
    // dungeon's gate (ENTER_GATE_TARGAET_REGION / _X / _Y / _Z; asserted when missing), its world
    // key (instance 0xFFFF) and its create parameters; the reference fortress (asserted and
    // logged without one) names the teleport (LinkedTeleportCodeName, case-insensitive) whose ID
    // becomes the gate point m_dw78 ("Can't find Linked Village Teleport (%s)" without one).
    // 1 on success, else 0.
    virtual int SetRecord(CInstanceSiegeFortress* pRecord);                 // 1
    // vf04 (0x62E160): the QWORD +0x80 (record asserted).
    virtual __int64 GetTaxIncome();                                         // 4
    // vf05 (0x62E180): sets the QWORD +0x80 (record asserted); eax: the low DWORD.
    virtual DWORD SetTaxIncome(__int64 nValue);                             // 5

    // sub_61E5A0 (fortress in eax): TRUE when the game server of the index +0x14 is this server
    // (g_pSelfBody->wID, the framework's self body 0xC8279C).
    BOOL IsOnThisServer();
    // sub_61D0F0 (fortress in eax, packet pushed; chunk 66): the packet to the players of the
    // fortress world (m_w10, 0xFFFF asserted), layer 1 (CGameWorldMgr::SendToWorldLayer; the
    // manager asserted). Returns its result.
    BOOL SendToFortressWorld(CMsg* pMsg);
    // sub_61E970 (fortress in esi, ratio pushed): the record's TaxRatio is set unless the
    // fortress is on this server; then 0x385F {7, FortressID, WORD ratio} to every player of
    // the game worlds.
    void SetTaxRatio(WORD wTaxRatio);
    // sub_61FA00 (fortress in eax): posts the AQ_Siege QUERY_SIEGE_7 of the fortress to the
    // overlap task 1. 1, 0 (asserted) on failure.
    int PostQuery7();
    // sub_62E1B0 (__thiscall, name pushed): a copy of the text goes to the record's
    // Introduction (sub_63C280, the column setter) when the fortress has a record.
    void SetIntroduction(const std::string* pText);
    SiegeFortressDungeon& GetDungeon() { return m_Dungeon; }
    // The guilds of the war (m_setWarGuild, guild IDs; CGameWorld_Siege::StartSiege / Slot39 /
    // 40 walk it) and the point ID m_dw78 (the key of the reference teleport map +0xB8,
    // CGameWorld_Siege::GetFortressGatePos).
    std::set<DWORD>& GetWarGuilds() { return m_setWarGuild; }
    // The owner side of the war (m_setOwnerGuild; CGameWorld_Siege::UpdateWarPlayers).
    std::set<DWORD>& GetOwnerGuilds() { return m_setOwnerGuild; }
    DWORD GetGatePointID() const { return m_dw78; }
    // sub_61CBA0 (fortress in eax; sub_62F940, the answer 0xB05E kind 25): the introduction
    // text of the record, NULL without a record.
    const char* GetGuildIntroduction();
    // sub_61E000 (fortress in eax, message pushed; sub_634850, the answer 0xB05E kind 24): the
    // number of structures (BYTE), then per structure its RefEventStructID and the minutes left
    // of its build time (GetRefExcept3 minus the minutes since its MakeDate, at least 0). TRUE.
    BOOL WriteStructRemainTimes(CMsg* pMsg);
    // sub_61D280 (fortress in eax; CGItemExpendable::vf330, CGObj::GetFortressTaxRate ...): the
    // guild of TempGuildID when set, else of GuildID (the record asserted before each read);
    // NULL for ID 0 or an unknown guild.
    CGuild* GetOwnerGuild();
    // sub_61D2E0 (fortress in eax; chunk 19): the alliance ID of the owner guild
    // (GetOwnerGuild, CGuild::GetAllianceIDChecked), 0 without an owner.
    DWORD GetOwnerAllianceID();
    // sub_61D300 (fortress in eax, guild ID pushed): TRUE when the guild is in the alliance of
    // the owner guild.
    BOOL IsAllianceGuild(DWORD dwGuildID);
    // sub_61D350 (fortress in esi, player in edi, error out in ebx): TRUE when the player is of
    // the fortress's guild (TempGuildID of the record when set, else GuildID) and slot 71 of the
    // player is 4; else *pwError 0x7C07 (another guild) / 0x7C06.
    BOOL CheckGuildMember(CGObjPC* pPC, WORD* pwError);
    // sub_61D540 (__thiscall; the fortress info writer of CSiegeFortressMgr::WriteGuildInfo):
    // FortressID, the name of the owner guild (TempGuildID when set, else GuildID; empty for a
    // guild not loaded here), the owner ID; for a known guild the master's name, the Introduction, the guild's CurCrestRev, the
    // alliance ID and its CurCrestRev (0, 0 without an alliance), else two empty strings and
    // three zero DWORDs. Then slot 41 / 42 and 44 / 45 of the fortress world (BYTE 0, or BYTE
    // 1 and the DWORD). With a guild ID: *pdwOut takes the FortressID when the guild owns the
    // fortress (GuildID or TempGuildID) or has a request.
    void WriteGuildInfo(CMsgStream* pStream, DWORD dwGuildID, DWORD* pdwOut);
    // sub_61D3D0 (player in eax, fortress in edi, error out pushed): the player may enter the
    // fortress world. Slot 71 of the player other than 4: 0x1C1A. While a siege runs: no guild
    // 0x1C1C, a guild that neither owns the fortress (GuildID) nor has a request 0x1C1C; the
    // owner guild and its alliance count against half the MaxAdmission (slot 40 of the world),
    // the others need slot 41 of the world (else 0x1C1E) and count against the MaxAdmission,
    // halved when the fortress has an owner (slot 39); a full side 0x1C1B. 1 when allowed.
    int CheckAdmission(CGObjPC* pPC, WORD* pwError);                        // 0x61D3D0
    // sub_61DC20 / sub_61DE10 (fortress in eax, message pushed; the answers 0xB05E kind 13 /
    // 17): the item forge of the kind (FindItemForge FALSE / TRUE): BYTE 1, ItemRefID, Amount
    // (WORD), Finished and the seconds to its FinishDate (__int64, 0 when Finished); BYTE 0
    // without one.
    void WriteItemForgeInfo0(CMsg* pMsg);                                   // 0x61DC20
    void WriteItemForgeInfo1(CMsg* pMsg);                                   // 0x61DE10
    // sub_61D980 (fortress in eax, message pushed): BYTE 1 when a request has the RequestType
    // 0, else 0.
    void WriteHasOpenRequest(CMsg* pMsg);
    // sub_61DA40 (message in edi, fortress in esi): the record's FortressID (4), TaxRatio (2)
    // and Tax (8).
    void WriteTaxInfo(CMsg* pMsg);
    // sub_6201A0 (flag in al, fortress in esi): saves the fortress (called with 0).
    void Save(BYTE byFlag);
    // sub_620270 (fortress in eax, guild ID pushed): a structure of the guild (slot 401) is of
    // type 5 (slot 253); the upgrade item is refused then.
    BOOL HasType5StructOfGuild(DWORD dwGuildID);                            // 0x620270
    // sub_620450 / sub_6203E0 (fortress in eax): the siege objects of type 1 or 4 (the guards)
    // / the structures of type 6 (the barricades); a BYTE count.
    BYTE CountGuards();                                                     // 0x620450
    BYTE CountBarricades();                                                 // 0x6203E0
    // Initialize_13 (0x621ED0; position in eax, fortress in ecx): a SiegeFortressObject block
    // (asserted) with the values and the record's FortressID goes to AQ_Siege
    // QUERY_SIEGE_OBJECT_ADD for the player; 1 when posted, else 0 (a failed Init logged) with
    // the job and the block back to their pools.
    int SpawnGuard(const Vector3* pPos, CGObjPC* pPC, DWORD dwGuildID, DWORD dwRefObjID,
                   DWORD dwMaxHP, WORD wRegion, float fAngle, BYTE byLevel);
    // Initialize_17 (0x622380; battle record in eax, fortress in ecx, flag pushed; sub_61F2D0,
    // sub_61F580): with bForce, or when the record's KillCount or KilledCount ends in 1 (% 10),
    // QUERY_SIEGE_BATTLE_RECORD_UPDATE of the battle record goes to the overlap task 1 (the job
    // back to its pool on failure: 0; a failed Init logged). 1 otherwise.
    int PostBattleRecordUpdate(SiegeFortressBattleRecord* pBattle, BYTE bForce);
    // Initialize_20 (0x6226B0; fortress in eax, ecx unused): the same with a SiegeFortressStruct
    // (state 0, MakeDate now) and QUERY_SIEGE_STRUCT_ADD.
    int BuildStruct(CGObjPC* pPC, DWORD dwGuildID, DWORD dwSpotID, DWORD dwRefObjID,
                    DWORD dwMaxHP);
    // Initialize_23 (0x6228F0; fortress in eax): the structure block of the request (asserted)
    // to QUERY_SIEGE_STRUCT_UPGRADE with the value.
    int AddRequest(CGObjPC* pPC, SiegeFortressStruct* pRequest, BYTE byValue);
    // sub_623280 (fortress in edi, job in esi): the job asserted, then OnQuerySucceeded for
    // bSuccess 1, else OnQueryFailed.
    void OnQueryDone(AQ_Siege* pJob, BOOL bSuccess);
    // sub_626BD0 (__stdcall: fortress, guild; sub_6232C0): the _RefSiegeFortressRewards rows of
    // the fortress for the guild: type 1 an item (AddItem_EXT, kind 6) for the guild master
    // when online (0x385F {0x14, 0} to him when it fails; both logged), type 5 the experience
    // for the alliance of the guild (when it has one) or the owner guild; any other type, a
    // missing guild, master or item row is logged and asserted and ends the function. Then
    // 0x385F {0x13} goes to the alliance (slot 33, when it got experience) or the owner guild
    // (slot 34) in the world. Nothing for a fortress without rewards.
    void GiveRewards(CGuild* pGuild);                                       // 0x626BD0
    // AQ_Siege statements of the fortress (every builder writes the statement into pstrQuery
    // and returns 0 when it cannot). DB_Update_SiegeFortress_2 (0x61E330, kind in ecx,
    // fortress in edx); sub_61E280 / sub_61E1D0 (query in ebx, fortress in esi).
    // Kinds 0 .. 9 only (the CharID from slot 224 of the player for 2, 3, 6 and 8; the cached
    // introduction m_str for 5); another kind is asserted and gives 0.
    BOOL BuildQuery(int nKind, __int64 nValue, CGObjPC* pPC, std::string* pstrQuery);
    BOOL BuildTempFinished(std::string* pstrQuery);
    BOOL BuildFinished(std::string* pstrQuery);
    // SiegeFortressMgr.cpp (the tax / NPC jobs): the fortress's owner guild is the player's guild
    // and the player (slot 224, the low DWORD) is its master. 0, 0x2806 (not the owner guild) or
    // 0x2807 (not the master).
    WORD CheckOwnerMaster(CGObjPC* pPC);

private:
    // The body of sub_61E1D0 / sub_61E280: the call of the procedure with the fortress ID; a
    // missing record is asserted twice, then read anyway.
    BOOL BuildFinishedCall(const char* pszFormat, std::string* pstrQuery);

public:

    // The game world of the fortress (WORD +0x10, asserted when 0xFFFF; layer 1) through the
    // game world manager (asserted). eax: the manager's result.
    // sub_61D140 / sub_61D190 (fortress in eax; sub_61F580, sub_626BD0, sub_6232C0): slots
    // 33 / 34 of the world with the two values; TRUE when the slot returned non-zero.
    BOOL CallWorldSlot33(DWORD dwArg1, DWORD_PTR dwArg2);                       // 0x61D140
    BOOL CallWorldSlot34(DWORD dwArg1, DWORD_PTR dwArg2);                       // 0x61D190
    // sub_61D1E0 / sub_61D230 (fortress in eax; sub_61D3D0): slot 39 / 40 of a siege world.
    int CallWorldSlot39();                                                  // 0x61D1E0
    int CallWorldSlot40();                                                  // 0x61D230
    // sub_61F230 (fortress in eax; sub_6232C0): slot 10 of the world with kind 4 (no 0xFFFF
    // check here).
    INT_PTR CallWorldSlot10Kind4();                                             // 0x61F230
    // sub_61F920 (fortress in eax; sub_626BD0): the players of the owner guild (GuildID) in
    // layer 1 of the world get the experience of their level times nMultiplier.
    void GiveExpToOwnerGuild(__int64 nMultiplier);                          // 0x61F920
    // sub_61F990 (fortress in edi; sub_626BD0): the same for the alliance of the owner guild;
    // nothing without an owner guild.
    void GiveExpToOwnerAlliance(__int64 nMultiplier);                       // 0x61F990

    // Initialize_18 (0x622460; damage in eax, fortress and player pushed; sub_6352C0): a new
    // record of instance table 0x2B (FortressID, the player's GuildID, the damage) in a new
    // SiegeFortressStoneState goes to QUERY_SIEGE_STONE_STATE_ADD (no player); posted, the stone
    // state joins m_listStoneState (1). Otherwise (a failed Init logged, a NULL stone state
    // asserted) the stone state goes back to its pool and the record to its table (asserted without
    // one): 0.
    int PostStoneStateAdd(int nDamage, CGObjPC* pPC);                       // 0x622460
    // Initialize_19 (0x622620; fortress in eax, stone state pushed):
    // QUERY_SIEGE_STONE_STATE_UPDATE of the stone state (no player).
    int PostStoneStateUpdate(SiegeFortressStoneState* pStoneState);         // 0x622620
    // Initialize_21 (0x6227A0; spot ID in eax, fortress in ecx, player pushed; sub_634020,
    // sub_634F60): QUERY_SIEGE_STRUCT_REMOVE of the structure of the spot; 0 (asserted)
    // without the structure.
    int PostStructRemove(DWORD dwSpotID, CGObjPC* pPC);                     // 0x6227A0
    // Initialize_14 (0x621FD0; object ID in eax, fortress in ecx, player pushed; sub_635100):
    // QUERY_SIEGE_OBJECT_REMOVE of the siege object of the ID; without one "CSiegeFortress::
    // RemoveSiegeObject pGObjFortressObject is NULL! (%d)" (0x2000001) and 0.
    int PostObjectRemove(DWORD dwObjectID, CGObjPC* pPC);                   // 0x621FD0
    // Initialize_15 (0x622090; fortress in eax, object pushed; sub_635130):
    // QUERY_SIEGE_OBJECT_UPDATE of the siege object (no player).
    int PostObjectUpdate(CGObjSiegeObject* pObject);                        // 0x622090
    // Initialize_22 (0x622850; fortress in eax; player, structure, value pushed):
    // QUERY_SIEGE_STRUCT_UPDATE of the structure with the zero-extended value.
    int PostStructUpdate(CGObjPC* pPC, CGObjSiegeStruct* pStruct, BYTE byValue); // 0x622850
    // AQ_Siege statements posted to the overlap task 1 (fortress in eax / ecx / pushed): the job,
    // AQ_Siege::Init with the kind and FortressID, CMainProcess::PostJobToTask; a job that
    // cannot be initialised or posted goes back to its pool. 1 on success, else 0.
    // Initialize (0x621220; sub_62F640): QUERY_SIEGE_TAX_RATIO with the ratio (sign-extended).
    int PostTaxRatio(CGObjPC* pPC, short nTaxRatio);                        // 0x621220
    // Initialize_2 (0x6212B0; Save, sub_62F4E0, sub_6351F0): QUERY_SIEGE_TAX_ACCUMULATE with the
    // record's Tax.
    int PostTaxAccumulate();                                                // 0x6212B0
    // Initialize_3 (0x621350, __stdcall; sub_62F7C0): QUERY_SIEGE_TAX_COLLECT; logs the tax.
    int PostTaxCollect(CGObjPC* pPC, __int64 nOffsetTax);                   // 0x621350
    // Initialize_4 (0x621420; sub_632100): QUERY_SIEGE_HIRED_NPC.
    int PostHiredNPC(CGObjPC* pPC, BYTE byHired);                           // 0x621420
    // Initialize_5 (0x6214B0, __stdcall; sub_61F260): QUERY_SIEGE_TEMPORAL_OWNER, then the
    // record's TempGuildID.
    int PostTemporalOwner(DWORD dwTempGuildID);                             // 0x6214B0
    // Initialize_6 (0x621550; sub_6232C0, sub_62FA80): 1 at once when the text equals m_str;
    // else m_str takes the text and QUERY_SIEGE_MODIFY_GUILD_INTRODUCTION is posted.
    int PostModifyIntroduction(CGObjPC* pPC, const std::string* pText);     // 0x621550
    // sub_621640 (player in eax, fortress in ecx; sub_62FE70): QUERY_SIEGE_6 with the value.
    int PostQuery6(CGObjPC* pPC, DWORD dwValue);                            // 0x621640
    // sub_6216D0 (player in eax, fortress in ecx; sub_630760): QUERY_SIEGE_8.
    int PostQuery8(CGObjPC* pPC);                                           // 0x6216D0
    // sub_621750 (fortress in eax; sub_6232C0, sub_6301A0): CreatedDungeonCount 0, then
    // QUERY_SIEGE_9. al: PostJobToTask's result, 0 after an assert.
    BYTE PostQuery9();                                                      // 0x621750
    // sub_62E230 (fortress in edi; sub_6301A0): the dungeon count of the record is set and the
    // date (year, month, day) of CreatedDungeonTime is not today. FALSE (asserted) without the
    // record.
    bool IsDungeonCountOutdated();                                          // 0x62E230

    // Chunk 50.
    // sub_61EE00 (fortress in edi): m_setWarGuild and m_setOwnerGuild emptied. eax: the head of
    // m_setOwnerGuild.
    void ClearGuildMaps();                                                  // 0x61EE00
    // Chunk 108.
    // sub_61EE70 (__stdcall fortress, flag; OnSiegeServerReady, the siege jobs): the owner side
    // (m_setOwnerGuild) and the war guilds (m_setWarGuild) from the requests and the owner
    // (GuildID for bFinal, else TempGuildID); see the definition.
    void BuildWarGuilds(BOOL bFinal);                                       // 0x61EE70
    // sub_61F130 (fortress in esi; CSiegeFortressMgr::OnGameWorldsCreated during a siege): the
    // final guild sets, a broken heart structure ends the temporal siege, the fortress world
    // gets kind 2 and +0x0C follows the type 2 structures. al: their count.
    BYTE OnSiegeServerReady();                                              // 0x61F130
    // sub_61FA80 (fortress in edi; CDataDrivenGameWorld::OnPCLeave): 0x385F {25, FortressID}
    // to the shard manager. al: the send's result (0 when no message was allocated).
    BYTE SendKind25ToShardManager();                                        // 0x61FA80
    // sub_61FAF0 (position out in ebx, fortress / guild / world out / region out pushed;
    // CGameWorld_Siege::GetReturnPoint): the first structure of type 5 owned by the guild gives
    // the world (m_w10), its region and position; the position is resolved on the navigation
    // mesh and moved 250 units into a random direction (ResolveMove). FALSE without such a
    // structure or when the place has no cell (*pwRegion and *pPos are set before that).
    BOOL GetStructTeleportPos(DWORD dwGuildID, WORD* pwWorld, WORD* pwRegion, Vector3* pPos);
    // sub_61FCE0 (fortress in ecx, message in edx; CGameWorld_Siege::SendSiegeStructInfo*):
    // {BYTE 15, FortressID, BYTE structure count}, then per structure RefEventStructID, RefObjID,
    // the HP and the State (WORD); a structure of type 5 adds BYTE 1 and the name of the owner
    // guild (BYTE 0 without the guild), any other BYTE 0. A NULL structure writes nothing.
    void WriteStructInfo(CMsg* pMsg);                                       // 0x61FCE0
    // Initialize_9 (0x621A70; fortress in eax, item forge pushed): QUERY_SIEGE_ITEM_FORGE_UPDATE
    // of the forge to the overlap task 1. 1; 0 (the job back to its pool; logged when Init
    // fails) on failure.
    int PostItemForgeUpdate(SiegeFortressItemForge* pForge);                // 0x621A70
    // Chunk 80: the request and item forge queries (a job the pool could not give fails in
    // InitAndPostJob; the original calls Init through NULL); a job that cannot be initialised ("Initialize(): Failed To Initialize
    // AQ_Siege::<kind>") or posted (overlap task 1) goes back to its pool. 1 on success.
    // Initialize_7 (0x621820; guild ID in eax; fortress, player, type pushed): a new
    // _SiegeFortressRequest record (table 0x28; FortressID, GuildID, RequestType) in a new
    // SiegeFortressRequest (a failed SetRecord asserts), QUERY_SIEGE_REQUEST_ADD with the type.
    // On failure the record goes back to its table (asserted without one); the request object
    // is not freed.
    int PostRequestAdd(DWORD dwGuildID, CGObjPC* pPC, BYTE byRequestType);  // 0x621820
    // Initialize_8 (0x6219D0; guild ID in eax, fortress in ecx, player pushed): the request of
    // the guild (FindRequest; 0 without one), QUERY_SIEGE_REQUEST_REMOVE.
    int PostRequestRemove(DWORD dwGuildID, CGObjPC* pPC);                   // 0x6219D0
    // Initialize_11 (0x621D40, __stdcall fortress, player, ItemRefID): the first item forge of
    // the ItemRefID (asserted without a record; 0 without such a forge),
    // QUERY_SIEGE_ITEM_FORGE_REMOVE.
    int PostItemForgeRemove(CGObjPC* pPC, int nItemRefID);                  // 0x621D40
    // Initialize_12 (0x621E30; fortress in eax; player, forge, WORD pushed):
    // QUERY_SIEGE_ITEM_FORGE_COLLECT of the forge with the WORD.
    int PostItemForgeCollect(CGObjPC* pPC, SiegeFortressItemForge* pForge, WORD wValue); // 0x621E30
    // sub_61E5C0 (fortress in ebx): the forge of each kind (FindItemForge FALSE, then TRUE) that
    // has finished now is saved (PostItemForgeUpdate). eax: the last call's result.
    int CheckItemForges();                                                  // 0x61E5C0
    // sub_6204E0 (player in edi, fortress pushed; the siege battle end): the buff of the
    // battle rank of the player's battle record (its rank byte +0x38) ends (the rank row's
    // BindedSkillID). Nothing without a record or for rank 0.
    void EndRankBuff(CGObjPC* pPC);                                         // 0x6204E0

    // Chunk 66.
    // sub_61E620 (__stdcall fortress, guild ID, request type; sub_62EE90 kind 12): unless the
    // fortress is on this server, a new _SiegeFortressRequest record (FortressID, GuildID,
    // RequestType) in a new SiegeFortressRequest joins m_mapRequest (a failed SetRecord asserts
    // and returns: the record stays taken). Then 0x385F {12, FortressID, type} to the local
    // members of the guild (the guild manager and the guild asserted).
    void AddGuildRequest(DWORD dwGuildID, BYTE byRequestType);              // 0x61E620
    // sub_61EA30 (__thiscall fortress, guild ID; kind 8): unless the fortress is on this server
    // the record's GuildID takes the guild. For a known guild: 0x385F {8, FortressID, guild
    // name, master name, Introduction, guild ID, CurCrestRev, alliance ID and its CurCrestRev
    // (0, 0 without an alliance)} to every game world (CSiegeFortressMgr::Broadcast), then
    // {16, FortressID, the count and the keys of m_setOwnerGuild} to the fortress world. A guild
    // without a master record is logged ("%d guild master pointer NULL") and asserted; the
    // first message is not freed then.
    void OnOwnerGuildChanged(DWORD dwGuildID);                              // 0x61EA30
    // sub_620570 (__stdcall fortress; PostSiegeFinished): every structure whose HP is below
    // its saved HP (unsigned) is saved (PostStructUpdate with no player and 0). 0 for a NULL
    // structure ("Abnormal SiegeStruct Information!! FortressID : %d") or a failed post
    // ("Failed to Update all siege struct!!! FortressID : %d, Struct ObjID : %d"), else 1.
    int UpdateAllStructs();                                                 // 0x620570
    // Initialize_24 (0x6229A0; fortress in eax, flag pushed): bFinal 0 posts
    // QUERY_SIEGE_TEMP_FINISHED, else QUERY_SIEGE_FINISHED (FortressID, GuildID) to the overlap
    // task 1; the final one first saves the structures (UpdateAllStructs) unless a temporal
    // owner other than the guild is set ("Failed to Update All Siege Struct!!! FortressID :
    // %d" and 0 when that fails). 1 when posted; else 0 with the job back to its pool (a failed
    // Init logged).
    int PostSiegeFinished(BOOL bFinal);                                     // 0x6229A0
    // sub_61F1E0 (fortress in esi): slot 10 of the fortress world with kind 3 (the game world
    // manager asserted), then PostSiegeFinished(TRUE) ("Failed Siege End[ApplySiegeFinished]"
    // when it fails).
    void ApplySiegeFinished();

    // Chunk 109.
    // sub_61F260 (fortress in esi; STRUCT_UPDATE answer for a broken heart): the guild with the
    // most damage on the stone becomes the temporal owner (PostTemporalOwner); posted, the guild
    // sets are built (BuildWarGuilds(FALSE)), QUERY_SIEGE_TEMP_FINISHED is posted ("Failed Siege
    // Fortress Heart Broken[ApplySiegeFinished]" when it fails) and the fortress world gets
    // slot 10 kind 5 (the game world manager asserted).
    void OnHeartBroken();                                                   // 0x61F260
    // sub_61E7E0 (__stdcall fortress, guild ID, type; the shard notice 0x385F kind 13): the first
    // request of the guild (its record asserted) goes back to its pool and leaves the map. Then
    // 0x385F {13, FortressID, type} to the local members of the guild (the guild manager
    // asserted; a missing guild is asserted and the call goes through NULL). eax: the
    // broadcast's.
    void RemoveGuildRequest(DWORD dwGuildID, BYTE byRequestType);           // 0x61E7E0
    // Initialize_10 (0x621B00; finish date in eax; fortress, player, ItemRefID, count, start
    // date, gold, GP pushed; sub_632660 / sub_632A50): a new _SiegeFortressItemForge record
    // (table 0x27; FortressID, ItemRefID, Amount (group 2), StartDate, Finished 0 (group 3),
    // FinishDate) in a new SiegeFortressItemForge goes to QUERY_SIEGE_ITEM_FORGE_ADD for the
    // player with the costs as the value (gold low, GP high); 1 when posted. Otherwise the job
    // goes back to its pool (a failed Init logged), a NULL forge or a failed SetRecord is
    // asserted, the record goes back to its table (asserted without one): 0. The forge object is
    // not freed (as in PostRequestAdd).
    int PostItemForgeAdd(const TIMESTAMP_STRUCT* pFinishDate, CGObjPC* pPC, DWORD dwItemRefID,
                         WORD wAmount, const TIMESTAMP_STRUCT* pStartDate, DWORD dwGold,
                         DWORD dwGP);                                       // 0x621B00
    // Initialize_16 (0x622120, __stdcall fortress, player, kills, deaths; sub_61F2D0,
    // sub_61F580): a new _SiegeFortressBattleRecord record (table 0x29; FortressID, the player's
    // CharID, KillCount / KilledCount (group 2), CurRank 0 (group 3), RankUpDate now) in a new
    // SiegeFortressBattleRecord goes to QUERY_SIEGE_BATTLE_RECORD_ADD (no player); posted, the
    // battle record joins m_mapBattleRecord by its CharID (1). Otherwise as PostItemForgeAdd: 0.
    int PostBattleRecordAdd(CGObjPC* pPC, int nKillCount, int nKilledCount); // 0x622120
    // sub_61F580 (fortress in ecx, killer in edx; sub_61F380, sub_61F3C0): a siege kill of the
    // player. Without a battle record PostBattleRecordAdd(1, 0); else KillCount + 1 (group 2).
    // Rank 6 or more: PostBattleRecordUpdate(0). Else with the next rank row (asserted and
    // logged without one: 0) whose ReqPKCount is reached (else 1): the buff of the current rank
    // ends, the next rank's skill (asserted and logged without one: 0) is used on the player
    // (asserted and logged when it fails: 0), the record takes the rank (SetRank), then 0x385F
    // {14, 0, the name, rank} to the alliance (slot 33) or the guild (slot 34) of the player in
    // the fortress world for the top rank 6, else {14, 1, rank} to the player; then
    // PostBattleRecordUpdate(1).
    int AddBattleKill(CGObjPC* pPC);                                        // 0x61F580
    // sub_61F380 (killer in eax, fortress in esi; sub_61F2D0): AddBattleKill of the killer; when
    // it gives 1 the killer gets the fortress info C (the record asserted): 1. 0 without the
    // killer (asserted) or for another result.
    int OnBattleKill(CGObjPC* pKiller);                                     // 0x61F380
    // sub_61F3C0 (__stdcall fortress, killer; sub_61F2D0): every party member of the killer
    // (other than him, alive, in his world, within 1000) gets AddBattleKill and on 1 the
    // fortress info C. 1; 0 without the killer (asserted and logged "Can't apply battle rank!!
    // Killer is NULL!!") or for a NULL member (asserted).
    int CreditPartyKills(CGObjPC* pKiller);                                 // 0x61F3C0
    // sub_61F2D0 (victim in eax, fortress in ecx, killer pushed; CSiegeFortressMgr::Sub635290): the
    // victim's KilledCount + 1 and PostBattleRecordUpdate(0), or PostBattleRecordAdd(0, 1)
    // without a battle record; the victim gets the fortress info C, then OnBattleKill and
    // CreditPartyKills of the killer. eax: CreditPartyKills'.
    int OnBattleDeath(CGObjPC* pVictim, CGObjPC* pKiller);                  // 0x61F2D0
    // sub_626180 (job in eax, fortress in ecx; OnQueryDone with 0): the failure answers of the
    // kinds (see the definition).
    void OnQueryFailed(AQ_Siege* pJob);                                     // 0x626180
    // sub_6232C0 (__fastcall fortress, job; OnQueryDone with 1): the success answers of the
    // kinds (see the definition).
    void OnQuerySucceeded(AQ_Siege* pJob);                                  // 0x6232C0
    // The structure part of the STRUCT_ADD / STRUCT_UPGRADE answers (inlined twice there;
    // rewrite helper): the new structure of the block in m_mapStruct, NULL on failure (the
    // block back to its pool).
    CGObjSiegeStruct* SpawnQueryStruct(SiegeFortressStruct*& pBlock, DWORD dwWorldLayer,
                                       const char* pszPosLog, CharData* pData);
    // The TEMP_FINISHED / FINISHED answer of sub_6232C0 (one block there; rewrite helper).
    void OnSiegeFinishQueryDone(AQ_Siege* pJob);                                              // 0x61F1E0

    // Chunk 86: the fortress parts of a stream (the owner's state blocks; a full stream asserts
    // and throws int 0, CByteStream::Write).
    // sub_61FF80 (stream in eax, fortress in ecx): BYTE 16, the FortressID (record asserted),
    // the count of m_setOwnerGuild (BYTE) and its keys.
    void WriteGuildListToStream(CByteStream* pStream);                      // 0x61FF80
    // sub_620090 (fortress in eax, player in edi, stream pushed): for a player of the owner
    // guild: BYTE 18, the FortressID and NPCHired (BYTE): 1. 0 without the player, an owner
    // guild or a guild of the player, or for another guild.
    int WriteOwnerStateToStream(CGObjPC* pPC, CByteStream* pStream);        // 0x620090
    // sub_620110 (player in ecx, fortress in edi, stream pushed): the battle record of the
    // player's CharID (the low half of slot 224): BYTE 17, the FortressID, KillCount and
    // KilledCount (the records asserted): 1; 0 without one.
    int WriteBattleRecordToStream(CGObjPC* pPC, CByteStream* pStream);      // 0x620110

private:
    // The common tail of the posts (rewrite helper): AQ_Siege::Init, then the overlap task 1.
    int InitAndPostJob(AQ_Siege* pJob, CGObjPC* pPC, int nKind, DWORD dwFortressID, __int64 nValue,
                       const char* pszInitLog, BOOL bAsserting);

public:  // public for the layout checks below (protected in the port; no effect on the code)
    DWORD                   m_dw78;         // +78
    DWORD                   m_dw7C;         // +7C not initialised
    __int64                 m_nTaxIncome;   // +80
    std::set<DWORD>         m_setWarGuild;  // +88 the other guilds of the war (sub_48F310 inserts)
    std::set<DWORD>         m_setOwnerGuild; // +94 the owner guild and its alliance in the war
    std::string             m_str;          // +A0 the last introduction text (PostModifyIntroduction)
    SiegeFortressDungeon    m_Dungeon;      // +BC
};

C_ASSERT(FIELD_OFFSET(CSiegeFortress, m_nTaxIncome) == 0x80);

C_ASSERT(FIELD_OFFSET(CSiegeFortress, m_str) == 0xA0);

C_ASSERT(FIELD_OFFSET(CSiegeFortress, m_Dungeon) == 0xBC);

C_ASSERT(sizeof(CSiegeFortress) == 0x100);

// ---------------------------------------------------------------------------------------------
// sSiegeQuestPCStatus (vftable 0xB0453C; CQue_sSiegeQuestPCStatus; pool 0xD15810): the count of
// the siege quest kills of one character for one quest type (CSiegeFortressMgr::m_vec14). Only
// the fields sub_62E550 resets; the size comes with the pool's AllocItemBlock (later chunk).
// C109: the RTTI names this layout sSiegeQuestPCStatus (its slot 0 0x62E580 clears +04 .. +0D
// and frees into the pool of sub_62E550); earlier chunks had the two names swapped.
struct sSiegeQuestPCStatus
{
    // vf00 (0x62E580): an entry in use is cleared and goes back to the pool; else "why do you
    // about to delete already deleted !!! [sSiegeQuestPCStatus]" and an assert.
    virtual void Release();                                                 // 0

    DWORD   m_dwCharID;     // +04 the key (the low DWORD of the killer's GetID64)
    DWORD   m_dwQuestType;  // +08 1 .. 7 (CSiegeFortressMgr::GetSiegeQuestType)
    BYTE    m_byCount;      // +0C the kills (against RewardConditionTargetCount)
    BYTE    m_bInUse;       // +0D
    // The pool getter (in-use byte set) and release (an entry in use is cleared and goes back to
    // the pool; the pointer NULL in any case).
    static sSiegeQuestPCStatus* New();                      // 0x62E540
    static void Delete(sSiegeQuestPCStatus** ppEntry);      // 0x62E550
};

// 0xD15810: the pool (its dynamic initializer comes with a later chunk).
extern CChunkAllocatorST<sSiegeQuestPCStatus> g_SiegeQuestPCStatusPool;

// sSiegeQuestAccumulateDamage (CQue_sSiegeQuestAccumulateDamage; pool 0xD15870): the damage one
// attacker did to
// one victim of a siege quest (CSiegeFortressMgr::m_map24 / m_map30). The size comes with the
// pool's AllocItemBlock (later chunk).
// C109: the RTTI name of this layout (vftable 0xB04544; see sSiegeQuestPCStatus).
struct sSiegeQuestAccumulateDamage
{
    // vf00 (0x62E600): the twin of sSiegeQuestPCStatus::Release (+04 .. +0C, in-use byte +10).
    virtual void Release();                                                 // 0

    DWORD   m_dwVictimGameID;   // +04 GetGameID (slot 3) of the victim
    DWORD   m_dwAttackerID;     // +08 the low DWORD of the attacker's GetID64 (the CharID)
    DWORD   m_dwDamage;         // +0C the damage summed up
    BYTE    m_bInUse;           // +10
    // The pool getter (in-use byte set) and release (an entry in use is cleared (+04 .. +0C) and
    // goes back to the pool; the pointer NULL in any case).
    static sSiegeQuestAccumulateDamage* New();              // 0x62E5C0
    static void Delete(sSiegeQuestAccumulateDamage** ppEntry); // 0x62E5D0
};

// 0xD15870: the pool (its dynamic initializer comes with a later chunk).
extern CChunkAllocatorST<sSiegeQuestAccumulateDamage> g_SiegeQuestAccumulateDamagePool;

