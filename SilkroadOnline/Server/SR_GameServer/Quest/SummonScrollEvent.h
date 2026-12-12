#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/QuestBase.h"

class IGObj;

struct GOBJ_ENTRY_POINT;

// SummonScrollEvent.h: CSummonScrollEvent (vftable 0xB3FB1C, 34 slots, 0x2C0 bytes), the base of
// the summon scroll / Pandora box events (CQEV_GUILD_SUPPORT 11000, CQEV_PANDORA_BOX_100LV 10100;
// the IDs 10005 and 10111 are handled too). Using the item (slot 1) summons monsters of the
// player's level around the player (one when the player is not in a party); a summoned monster
// that dies (event 6, slot 28) drops gold three times and one pay item picked by the ratios.
// Slot 21 (the set-up of the derived event) is pure.
//
// Slots 0, 5 .. 16, 18 and 19 are the CQuestBase ones.

class CSummonScrollEvent : public CQuestBase
{
public:
    // CSummonScrollEvent::ctor (0x933560, chunk 105; the name in edx, the object pushed):
    // CQuestBase, the ID 0, both WORDs of m_dwWorldInstance 1.
    explicit CSummonScrollEvent(const char* pszCodeName);
    // 20 (vf20 0x9335D0, the scalar deleting destructor; sub_9335F0 the destructor: the string
    // only).
    virtual ~CSummonScrollEvent();                                          // 20

    // 1 (vf01 0x933B90): the player (dwArg1) uses the item (dwArg2).
    virtual int CheckRaise(DWORD_PTR dwArg1, DWORD_PTR dwArg2);                     // 1
    // 2 (vf02 0x933880): the events 4, 6, 9, 15, 20, 21 and 28 go to slots 27 .. 33.
    // 2
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer);
    // 3 (vf03 0x934A20): the handlers of the events 4 and 21 into the volatile event data.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 4 (vf04 0x933860): the log line only.
    virtual int Slot04();                                                   // 4
    // 17 (vf17 0x933640): the set-up (slot 21), the item code names checked, the drop items
    // registered (slot 25), the cumulative ratios, the summoned monsters registered (slot 26).
    virtual int Slot17();                                                   // 17

    // 21: pure; the set-up of the derived event (ID, counts, ratios, items).
    virtual int SetupConfig() = 0;                                          // 21
    // 22 (nullsub_1 0x66B100, ret): the level -> monster table of the derived event (C133:
    // CQEV_PANDORA_BOX_100LV's slot 21 calls it; the name from its override).
    virtual void SetupLevelMonsters()
    {
    }
    // 23 (nullsub_7 0x934DA0, ret 0xC): the monsters of a level (C133: the arguments from
    // CQEV_PANDORA_BOX_100LV's slot 24, which fills an EDA_SpawnGObj's list and count); eax is
    // not set; 0 here.
    virtual int GetLevelMonsters(int nLevel, DWORD* pdwRefObj, BYTE* pbyCount)
    {
        return 0;
    }
    // 24 (ReturnConst_1_5 0x9856E0, ret 8): the use of event 10100 (the Pandora box of
    // CQEV_PANDORA_BOX_100LV): the player and its position.
    virtual int OnUseBox(IGObj* pPlayer, GOBJ_ENTRY_POINT* pPos)
    {
        return 1;
    }
    // 25 (vf25 0x934B20; the code of 0x926B20, CQuestBase::RegisterAtRefObj): the event is
    // registered at the reference object of the drop item code name.
    virtual int RegisterAtItem(const char* pszCodeName);                    // 25
    // 26 (vf26 0x933980): the event is registered at the reference object of the monster code
    // name in g_mapRefObjEventIDs (once).
    virtual int RegisterAtMob(const char* pszCodeName);                     // 26
    // 27 / 28 (vf27 0x9348B0 / vf28 0x9348F0): the events 4 and 6.
    virtual INT_PTR OnEvent04(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 27
    virtual INT_PTR OnEvent06(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 28
    // 29 .. 33 (nullsub_6 0x92F270, ret 0x10): the events 9, 15, 21, 20 and 28; eax is not
    // set; 0 here.
    virtual INT_PTR OnEvent09(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 29
    {
        return 0;
    }
    virtual INT_PTR OnEvent15(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 30
    {
        return 0;
    }
    virtual int OnEvent21(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 31
    {
        return 0;
    }
    virtual int OnEvent20(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 32
    {
        return 0;
    }
    virtual int OnEvent28(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 33
    {
        return 0;
    }

    // sub_934A70 (event in edx): the cumulative ratios of the pay items. Returns the address of
    // the last one written.
    float* BuildCumulativeRatios();
    // sub_934AB0 (event in eax): a pay item index by a draw of 0 .. 100 against the cumulative
    // ratios (the first one above the draw); 0 when none is.
    int PickPayItemIndex();
    // sub_933EE0 (player in ecx, event and count pushed): event 11000: nCount monsters
    // MOB_EVE_STRONG_* of the player's level (30 .. 110; nothing below 30) around the player.
    void SummonStrongMonsters(IGObj* pPlayer, int nCount);
    // sub_934470 (the same registers): nCount monsters of the first level band (up to 90) that
    // holds the player's level (nothing below 10) around the player.
    void SummonMonsters(IGObj* pPlayer, int nCount);
    // sub_934CC0 (code name in edx; no object): the reference object ID of the code name; an
    // assert and 0 without one.
    static DWORD GetRefObjID(const char* pszCodeName);

    int             m_nPayItemCount;        // +030
    int             m_nRatioCount;          // +034
    int             m_nDropItemCount;       // +038
    float           m_afCumRatio[40];       // +03C
    float           m_afDropRatio[20];      // +0DC as in CNormalEvent; not read in chunk 63
    float           m_afRatio[40];          // +12C percent per pay item
    const char*     m_apszPayItem[40];      // +1CC
    const char*     m_apszDropItem[20];     // +26C the scroll / box items
    // +2BC the game world and layer of the summons (the ctor sets both WORDs to 1; slot 1 copies
    // the player's GetWorldID).
    DWORD           m_dwWorldInstance;
};

C_ASSERT(FIELD_OFFSET(CSummonScrollEvent, m_nPayItemCount) == 0x30);
C_ASSERT(FIELD_OFFSET(CSummonScrollEvent, m_afCumRatio) == 0x3C);
C_ASSERT(FIELD_OFFSET(CSummonScrollEvent, m_afRatio) == 0x12C);
C_ASSERT(FIELD_OFFSET(CSummonScrollEvent, m_apszPayItem) == 0x1CC);
C_ASSERT(FIELD_OFFSET(CSummonScrollEvent, m_apszDropItem) == 0x26C);
C_ASSERT(FIELD_OFFSET(CSummonScrollEvent, m_dwWorldInstance) == 0x2BC);
C_ASSERT(sizeof(CSummonScrollEvent) == 0x2C0);
