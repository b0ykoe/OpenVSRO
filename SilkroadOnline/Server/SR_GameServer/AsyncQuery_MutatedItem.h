#pragma once

#include <string>

#include "SR_GameServer/AsyncQuery_LogWriter.h"

class CInstanceItem;

// The changes of an AQ_MutatedItem (the flags of sub_4EF8B0, CGObjPC slot 350 item): bit 0 the
// reference item, the other bits the dirty field groups of the record.
enum
{
    MUTATED_ITEM_REFITEMID  = 0x01,
};

// AQ_MutatedItem (vftable 0xAE3A68, 0x58 bytes): writes a changed item of a player's inventory
// (a new REFITEMID and / or the dirty columns) as one UPDATE statement.
class AQ_MutatedItem : public AQ_Base
{
    AQ_JOB_PARTS(AQ_MutatedItem)
public:
    // AQ_MutatedItem::ctor (0x44f040)
    AQ_MutatedItem();
    // sub_44F0C0 (deleting vf00 0x44fc00): the members only (no ReleaseId).
    virtual ~AQ_MutatedItem() {}                                            // 0

    // AQ_MutatedItem::vf02 (0x44f180)
    virtual void ReleaseId();                                               // 2
    // sub_4395C0 (shared with AQ_AvatarSpecial slot 6): m_strQuery on connection 0.
    virtual bool Execute();                                                 // 6
    // sub_451150 / sub_44F3F0 (shared with AQ_ItemQuotation, AQ_Trijob): the player of the JID
    // gets the answer (slot 373). Always true.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    // sub_44F420 (shared with AQ_CharDataSaver, AQ_BindOptionWithItem): the player of the JID
    // (asserted) is busy (slot 342 with 1).
    virtual void OnPost();                                                  // 9
    // sub_465670 (shared with AQ_ItemQuotation, AQ_Trijob): slot 342 with 0 for the player of
    // the JID.
    virtual void OnUnpost();                                                // 10

    // sub_44F1B0 (flags in al, job in esi, __stdcall; sub_4EF8B0): the owner task and the
    // statement; the values only when it could be built.
    BOOL Init(BYTE byFlags, DWORD dwJID, BYTE bySlot, CInstanceItem* pItem, DWORD dw28,
              WORD w50, DWORD_PTR dw54);

private:
    // DB_Update_ITEMS (0x44f230, job in ecx, flags in bl): only MUTATED_ITEM_REFITEMID gives
    // the plain REFITEMID update; otherwise the update of all dirty groups, with bit 0 the
    // REFITEMID column inserted after its "SET". FALSE (flags 0 asserted) when nothing is built.
    BOOL BuildQuery(BYTE byFlags, CInstanceItem* pItem);

public:
    DWORD           m_dw28;         // +28
    DWORD           m_dwJID;        // +2C the player
    BYTE            m_bySlot;       // +30 the inventory slot of the item
    BYTE            m_byFlags;      // +31 MUTATED_ITEM_* and the groups
    std::string     m_strQuery;     // +34
    WORD            m_w50;          // +50
    DWORD_PTR       m_dw54;         // +54
};

C_ASSERT(FIELD_OFFSET(AQ_MutatedItem, m_dw28) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_MutatedItem, m_byFlags) == 0x31);

C_ASSERT(FIELD_OFFSET(AQ_MutatedItem, m_strQuery) == 0x34);

C_ASSERT(FIELD_OFFSET(AQ_MutatedItem, m_w50) == 0x50);

C_ASSERT(FIELD_OFFSET(AQ_MutatedItem, m_dw54) == 0x54);

C_ASSERT(sizeof(AQ_MutatedItem) == 0x58);

AQ_JOB_POOL_DECL(AQ_MutatedItem);
