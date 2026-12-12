#pragma once
#include <winsock2.h>
#include <windows.h>
#include <string>
#include <vector>

// Enchant.cpp: the enchant operations of a player (CEnchant, RTTI, vftable 0xAF6854, 13 slots)
// and the stone / avatar enchantments of this file (CEnchant_EnchantAttrStone,
// CEnchant_EnchantMagicStone, CEnchant_EnchantAvatarItem). The factory of the make-stuff
// request (sub_506740, by the kind at CGObjPC +0x2211) creates one per request with operator
// new and frees it with operator delete: there is no virtual destructor and none is run.
//
// The items of an operation are the five make-stuff entries of the player (CGObjPC +0x2242,
// PC_MAKESTUFF_STATE::aEntry): entry 0 the target item, entry 1 the stone, 2 .. 4 the other
// materials. The five entries the object itself carries (+08) are set to {0xFF, 0, 0} by the
// constructor and never used.

class CGItem;

class CGObjPC;

struct PC_MAKESTUFF_ENTRY;

// ---------------------------------------------------------------------------------------------
// CEnchant (vftable 0xAF6854; slots 0, 1, 5, 6, 7 and 9 are pure)

class CEnchant
{
public:
    // The inlined constructor of the derived constructors.
    explicit CEnchant(CGObjPC* pPC);

    // Slot 0: the item goes into its make-stuff entry; 1 or the error.
    virtual WORD SetItem(DWORD dwSlot, CGItem* pItem) = 0;                  // 0
    // Slot 1: the operation; *pdwFlags 1 on success (the factory also reads 0x10 / 0x40).
    virtual WORD Execute(DWORD* pdwFlags) = 0;                              // 1
    // CEnchant::vf02 (0x501C00): the items of the entries are deleted from the inventory
    // (DelItem_EXT kind 6 for an item 3-2-3-1, 0 for any other), the target (entry 0) only
    // with bWithTarget.
    virtual void ConsumeItems(BOOL bWithTarget);                            // 2
    // CEnchant::vf03 (0x501D10, ecx unused): the plus (OptLevel) of the item, 0 for NULL.
    virtual BYTE GetOptLevel(CGItem* pItem);                                // 3
    // CEnchant::vf04 (0x501CD0): the target and the stone are there and the target is an
    // equipment.
    virtual WORD CheckItems();                                              // 4
    virtual WORD Slot05() = 0;                                              // 5
    // Slot 6: the success ratio of the stone.
    virtual int GetSuccessRatio() = 0;                                      // 6
    // Slot 7 (_SumSuccessRatio): the ratio of the roll.
    virtual int SumSuccessRatio() = 0;                                      // 7
    // CEnchant::vf08 (0x501D30, ecx unused): the attribute count of an equipment (weapon 7,
    // armor / shield 6, accessory 2); 0 for no equipment, asserted 0 for an equipment of no
    // known kind.
    virtual BYTE GetAttrCount(CGItem* pItem);                               // 8
    // Slot 9 (_BlessItem): the change of the target.
    virtual WORD BlessItem(DWORD* pdwFlags) = 0;                            // 9
    // CEnchant::vf10 (0x501DC0): a new variance for the attribute byAttr; logged (0x87).
    virtual WORD SetEnchantAttrToAttrAssim(CGItem* pItem, BYTE byAttr);     // 10
    // CEnchant::vf11 (0x502040): a new value for the magic parameter byOptSlot; logged (0x84).
    virtual WORD SetEnchantMagicToAttrAssim(CGItem* pItem, BYTE byOptSlot); // 11
    // CEnchant::vf12 (0x502350): the value of the attribute byAttr of the target (by the
    // equipment kind; two WORDs for a weapon's ranges), 0 without a target.
    virtual int GetAttrValue(BYTE byAttr);                                  // 12

    // sub_502900 (enchant in eax; the factory): the make-stuff entries of the player.
    PC_MAKESTUFF_ENTRY* GetEntries();
    // sub_502910 (enchant in edi, item in esi, slot pushed): a rent item must have rent state 1;
    // then slot 0. 2 for NULL.
    WORD InsertItem(DWORD dwSlot, CGItem* pItem);

protected:
    PC_MAKESTUFF_ENTRY* GetEntry(int nIndex);
    CGItem* GetTarget();
    CGItem* GetStone();
    // The body of slot 1 of the three stone / avatar classes (0x5032A0, 0x503680, 0x503FC0):
    // the roll against SumSuccessRatio (5 .. 100), then BlessItem, the stats and the UPDATE of
    // the target; a failed roll logs byFailOp and consumes the materials (0x5423).
    WORD ExecuteStoneEnchant(DWORD* pdwFlags, BYTE byFailOp, BOOL bAvatar);

public:
    CGObjPC*    m_pPC;              // +04
    struct Entry
    {
        DWORD   dwSlot;
        DWORD_PTR   dw4;
        DWORD   dw8;
    };
    Entry       m_aEntry[5];        // +08 {0xFF, 0, 0}, unused
};

C_ASSERT(sizeof(CEnchant) == 0x44);
