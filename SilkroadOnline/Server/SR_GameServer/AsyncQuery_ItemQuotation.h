#pragma once

#include "BSLib/DB/Database.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"

// AQ_ItemQuotation (vftable 0xAE3B4C, 0x3C bytes): the _Quot records (shard table 9) of an NPC
// selected for a player; the answer (slot 373) takes them from GetRecords.
class AQ_ItemQuotation : public AQ_Base
{
    AQ_JOB_PARTS(AQ_ItemQuotation)
public:
    // AQ_ItemQuotation::ctor (0x450fb0): the list only (m_nType stays -1 until Init).
    AQ_ItemQuotation() {}
    // AQ_ItemQuotation::dtor (0x451020, deleting vf00 0x4519e0): the list (not the records).
    virtual ~AQ_ItemQuotation() {}                                          // 0

    // AQ_ItemQuotation::vf02 (0x451130): the IDs; the list is emptied (not the records).
    virtual void ReleaseId();                                               // 2
    // AQ_ItemQuotation::vf06 (0x4511a0): "WHERE AssocNPC=%d and Service <> 0" on table 9,
    // connection 1; false (asserted) when the clause does not fit or the select fails.
    virtual bool Execute();                                                 // 6
    // sub_451150 / sub_44F3F0 (shared with AQ_MutatedItem, AQ_Trijob): the player of the JID
    // gets the answer (slot 373). Always true.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    // sub_451180 (shared with AQ_Trijob): the player of the JID is busy (slot 342 with 1).
    virtual void OnPost();                                                  // 9
    // sub_465670 (shared with AQ_MutatedItem, AQ_Trijob): slot 342 with 0.
    virtual void OnUnpost();                                                // 10
    // AQ_ItemQuotation::vf12 (0x451280): the selected records.
    virtual CDBRecordList* GetRecords();                                    // 12

    // sub_4510E0 (NPC in ecx, JID in eax, job in esi; sub_51A8C0): the type, the values and the
    // owner task. Always TRUE.
    BOOL Init(DWORD_PTR dwNpcID, DWORD_PTR dwJID);

public:
    DWORD_PTR       m_dwNpcID;      // +28 AssocNPC
    DWORD           m_dwJID;        // +2C the player
    CDBRecordList   m_listRecord;   // +30 CInstanceQuot
};

C_ASSERT(FIELD_OFFSET(AQ_ItemQuotation, m_dwNpcID) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_ItemQuotation, m_dwJID) == 0x2C);

C_ASSERT(FIELD_OFFSET(AQ_ItemQuotation, m_listRecord) == 0x30);

C_ASSERT(sizeof(AQ_ItemQuotation) == 0x3C);

AQ_JOB_POOL_DECL(AQ_ItemQuotation);
