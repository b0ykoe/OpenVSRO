#pragma once

#include <windows.h>
#include <sqltypes.h>

#include "BSLib/BSDebug.h"
#include <map>
#include <string>
#include <winsock2.h>
#include <list>
#include <vector>
#include "BSLib/DB/Database.h"

class CMsg;

// The game time of the server (CGame + 0x10): a game day lasts m_dwRate real minutes (30), one
// game second is 1000 * m_dwRate / 1440 ms. The time is the base in seconds plus the game
// seconds since m_dwStartTick; m_dwWrapCount counts the wraps of GetTickCount that Restart saw.
class CGameTime
{
public:
    // sub_427630
    CGameTime();
    // GetTickCount_wrap_3 (0x427660, object in esi): starts at day 0, 00:00. Returns 1.
    INT_PTR Start();
    // sub_427690 (day in edi, object in esi): starts at the day / hour / minute. Returns 1.
    BOOL SetTime(WORD wDay, BYTE byHour, BYTE byMinute);
    // GetTickCount_wrap_4 (0x4276E0, object in esi): the last tick and the wrap count.
    void Restart();
    // sub_427720 (object in edi): day, hour and minute of the current tick.
    void Advance();

    WORD GetDay() const                         { return m_wDay; }
    BYTE GetHour() const                        { return m_byHour; }
    BYTE GetMinute() const                      { return m_byMinute; }
    void SetHourField(BYTE byHour)              { m_byHour = byHour; }
    // sub_4F8240 (time in eax, message in esi; sub_530D60): day, hour, minute (the 0x3027
    // message).
    void WriteToMsg(CMsg* pMsg) const;

private:
    // The milliseconds of a game second (1000 * rate / 1440).
    DWORD GetTicksPerSecond() const             { return 1000 * m_dwRate / 1440; }

public:
    DWORD               m_dwRate;           // +00 real minutes of a game day
    DWORD               m_dwStartTick;      // +04
    DWORD               m_dwLastTick;       // +08
    DWORD               m_dwWrapCount;      // +0C
    WORD                m_wDay;             // +10
    BYTE                m_byHour;           // +12
    BYTE                m_byMinute;         // +13
    DWORD               m_dwUpdateTick;     // +14
    unsigned __int64    m_qwBaseSeconds;    // +18
};

C_ASSERT(FIELD_OFFSET(CGameTime, m_wDay) == 0x10);

C_ASSERT(FIELD_OFFSET(CGameTime, m_dwUpdateTick) == 0x14);

C_ASSERT(FIELD_OFFSET(CGameTime, m_qwBaseSeconds) == 0x18);

C_ASSERT(sizeof(CGameTime) == 0x20);

// sub_47ECA0 (first stamp in eax, unit in ebx, second stamp in edi; sub_4F9820): the time from
// the first to the second stamp (local times) in days (unit 0), total hours (1), total minutes
// (2) or seconds (3); 0 for another unit.
LONG Timestamp_GetSpan(const TIMESTAMP_STRUCT* pFrom, int nUnit, const TIMESTAMP_STRUCT* pTo);

// sub_426B00 (name in ecx): the value of a setting of the SR_GameServer block of server.cfg
// (g_ServerGlobals.mapExtra, 0xD6780C), NULL without one.
const char* GameConfig_GetValue(const char* pszName);

// sub_427050 (InitializeGame): the rates, the switches and the fees of the settings.
void GameConfig_LoadRates();

// The values sub_427050 sets (the rates are percent values / 100).
extern float    g_fExpRatio;                    // 0xC82518 ExpRatio, 1.0 .. 2.5

extern float    g_fExpRatio2;                   // 0xC8251C ExpRatioParty, 1.0 .. 2.5

extern float    g_fDropItemRatio;               // 0xC82520 DropItemRatio, 1.0 .. 3.0

extern float    g_fDropGoldAmountCoef;          // 0xC82524 DropGoldAmountCoef, 1.0 .. 2.5

extern float    g_fHwanGainFactor;              // 0xC82528 HwanGainFactor, 1.0 .. 10.0

extern float    g_fMonsterAggroLinkDecreaseRatio;   // 0xC8252C (default 0.5)

extern int      g_bFormulaDebugMessage;         // 0xC82530 ShowFormulaDetail == 1

extern int      g_bDisplayWindowUpdate;         // 0xC82534 ShowGameServerDisplay == 1

extern WORD     g_wGiantMonsterSpawnRatio;      // 0xC82538 (default 14)

extern float    g_fPCSpeedRatio;                // 0xC8253C PCSpeedRatio, 1.0 .. 3.0

extern int      g_bGObjCountEnabled;            // 0xC82540 (1)

extern DWORD    g_dwC82544;                     // 0xC82544 (0)

extern int      g_bWinterEvent2009;             // 0xC82564 WINTER_EVENT_2009 == EVENT_ON

extern float    g_fServerEventExpBonus;         // 0xC82568 (0)

extern float    g_fServerEventSPBonus;          // 0xC8256C (0)

extern DWORD    g_bEnableScheduleJobLogFatal;   // 0xC82570 EnableScheduleJobLogFatal >= 1

// The character data a game object is created from (RTTI CharData, vftable 0xAE0830; PCData
// derives from it): the character record and lists of the records that belong to it (they go
// back to their tables of the shard database on Release; the slots are those of
// ShardDB.cpp). The vectors +08 / +24 hold the slots of the loaded items (sub_44A9A0: +08 the
// inventory, +24 the avatar inventory).
struct CharData
{
public:
    typedef std::vector<DWORD>  ValueVector;

    // sub_426690
    CharData();
    // CharData::dtor (0x426570): Release, then the members.
    virtual ~CharData();                                                    // 0
    // CharData::vf01 (0x426440): empties every container and the three counters.
    virtual void Clear();                                                   // 1
    // CharData::vf02 (0x430EB0): with a shard database, the records go back to their tables
    // and every container is emptied.
    virtual void Release();                                                 // 2
    // CharData::vf03 (0x424810): TRUE when the record, the vector +08 and the lists +18 / +54
    // are empty.
    virtual BOOL IsEmpty();                                                 // 3

public:
    CDBRecord*      m_pRecord;      // +04 CInstancePC (slot 1), a COS (slot 7) or a fortress
    ValueVector     m_vecInventorySlot; // +08
    CDBRecordList   m_listItem;     // +18 slot 4 (CInstanceItem)
    ValueVector     m_vecAvatarSlot; // +24
    CDBRecordList   m_listAvatarItem; // +34 slot 4 (CInstanceItem): the avatar inventory (kind 5)
    CDBRecordList   m_listTimedJob; // +40 back to the table of its first record
    DWORD           m_dw4C;         // +4C
    DWORD           m_dwSummonerGameID; // +50
    CDBRecordList   m_listBindingOption;    // +54 slot 0x33 (CInstanceBindingOptionWithItem)
    CDBRecordList   m_listRentItemInfo;     // +60 slot 0x34 (CInstanceRentItemInfo)

public:
    // Former free functions (R4b, CharData placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CharData.
    // sub_43D2C0 (kind in ecx, __stdcall): deletes the expired rent items of the storage
    // (_DelExpiredRentItemInStorage), then loads the slots of its items into pData (vector +08, or
    // +24 for the avatar inventory) and its items (list +18, or +34), their binding options (+54) and
    // rent infos (+60). FALSE on failure.
    BOOL LoadStorage(int nKind, DWORD dwStorageID);         // 0x43D2C0
    // sub_43E630 (list in ecx, __cdecl; also AQ_COSManipulator::vf06): the timed jobs of a COS
    // (slot 0x12 CInstanceTimedJobForPet) on connection nConn.
    static bool LoadTimedJobForPet(CDBRecordList* pList, DWORD dwCOSID, int nConn); // 0x43E630
    // sub_44A9A0 (flag in eax, data in edx, list in ecx): SlotList_ToVector into pData->m_vecInventorySlot
    // (bAvatar 0) or pData->m_vecAvatarSlot (bAvatar 1); any other value asserts.
    void SetItemSlots(int bAvatar, CDBRecordList* pSlots);  // 0x44A9A0
};

C_ASSERT(FIELD_OFFSET(CharData, m_pRecord) == 0x04);

C_ASSERT(FIELD_OFFSET(CharData, m_vecInventorySlot) == 0x08);

C_ASSERT(FIELD_OFFSET(CharData, m_listItem) == 0x18);

C_ASSERT(FIELD_OFFSET(CharData, m_vecAvatarSlot) == 0x24);

C_ASSERT(FIELD_OFFSET(CharData, m_listAvatarItem) == 0x34);

C_ASSERT(FIELD_OFFSET(CharData, m_listTimedJob) == 0x40);

C_ASSERT(FIELD_OFFSET(CharData, m_dw4C) == 0x4C);

C_ASSERT(FIELD_OFFSET(CharData, m_listBindingOption) == 0x54);

C_ASSERT(FIELD_OFFSET(CharData, m_listRentItemInfo) == 0x60);

C_ASSERT(sizeof(CharData) == 0x6C);
