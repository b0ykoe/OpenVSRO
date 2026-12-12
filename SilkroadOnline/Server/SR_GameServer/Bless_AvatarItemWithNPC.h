#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>

// BlessAvatarItemWithNPC.cpp: the magic option an NPC puts on an avatar item (RTTI
// CBless_AvatarItemWithNPC, vftable 0xAF69E4, 10 slots, 0x2C bytes). The 0x34AA request
// (CGObjPC::OnBlessAvatarItemReq) creates one, runs it and deletes it; the text names the magic
// option. It is no CEnchant.

class CGItem;
class CGObjPC;

// The results of slot 0 / 1 / 9.
enum
{
    BLESS_AVATAR_ERR_FAILED         = 2,
    BLESS_AVATAR_ERR_NO_ITEM        = 3,    // no item (slot 9) / a rent item not in use (slot 1)
    BLESS_AVATAR_ERR_MAX            = 6,    // the parameters are full or at their maximum
    BLESS_AVATAR_ERR_ROLL           = 7,    // the roll failed, or no item after the bless
    BLESS_AVATAR_ERR_NO_OPTION      = 10,   // no such magic option, or not for this item
    BLESS_AVATAR_ERR_NO_LEVEL       = 11,
};

class CBless_AvatarItemWithNPC
{
public:
    // sub_5053F0 (player in ecx, object pushed).
    explicit CBless_AvatarItemWithNPC(CGObjPC* pPC);
    // sub_507C80 (__stdcall; inlined into the delete of the request): the text only; not
    // virtual.
    ~CBless_AvatarItemWithNPC();

    // CBless_AvatarItemWithNPC::vf00 (0x5056E0): the roll (5 .. 100) against slot 8, slot 9,
    // the stats and the UPDATE of the item; *pdwFlags 1 on success.
    virtual WORD Execute(DWORD* pdwFlags);                                  // 0
    // CBless_AvatarItemWithNPC::vf01 (0x5055A0): a rent item must be in use (rent state 1);
    // then slots 4, 6 and 2.
    virtual WORD Init(DWORD_PTR dwSlot, CGItem* pItem, std::string strText);    // 1
    // CBless_AvatarItemWithNPC::vf02 (0x505450): m_strText = strText.
    virtual void SetText(std::string strText);                              // 2
    // CBless_AvatarItemWithNPC::vf03 (0x5054D0): a copy of m_strText (asserted when empty).
    virtual std::string GetText();                                          // 3
    // CBless_AvatarItemWithNPC::vf04 (0x505550).
    virtual void SetSlot(DWORD dwSlot);                                     // 4
    // Obj::GetField_0x9 (0x871BA0, identical code folded): m_dwSlot.
    virtual DWORD GetSlot();                                                // 5
    // CBless_AvatarItemWithNPC::vf06 (0x505580): asserted for NULL, set anyway.
    virtual void SetItem(CGItem* pItem);                                    // 6
    // Obj::GetField_0xA (0x823DB0, identical code folded): m_pItem.
    virtual CGItem* GetItem();                                              // 7
    // 0x504D00 (identical code folded): 100.
    virtual int GetSuccessRatio();                                          // 8
    // CBless_AvatarItemWithNPC::vf09 (0x505810): adds or raises the magic option of the text;
    // logged (0x94).
    virtual WORD BlessItem(DWORD* pdwFlags);                                // 9

public:
    CGObjPC*        m_pPC;          // +04
    std::string     m_strText;      // +08
    DWORD           m_dwSlot;       // +24 the inventory slot of the item
    CGItem*         m_pItem;        // +28
};

C_ASSERT(sizeof(CBless_AvatarItemWithNPC) == 0x2C);
