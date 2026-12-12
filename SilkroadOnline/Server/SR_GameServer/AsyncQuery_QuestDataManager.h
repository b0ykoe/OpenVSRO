#pragma once

#include "SR_GameServer/AsyncQuery_LogWriter.h"

// The operations of an AQ_QuestDataManager (the callers CGObjPC slots 98 / 99 / 100 through
// sub_570CB0 / sub_570F10 / sub_571170 pass 0 / 1 / 2).
enum
{
    QUEST_MANAGE_OP_0   = 0,
    QUEST_MANAGE_OP_1   = 1,
    QUEST_MANAGE_OP_2   = 2,
};

// AQ_QuestDataManager (vftable 0xAE44CC, 0x13C bytes): runs _quest_manage for a quest of a
// player.
class AQ_QuestDataManager : public AQ_Base
{
    AQ_JOB_PARTS(AQ_QuestDataManager)
public:
    // AQ_QuestDataManager::ctor (0x455e50): the type only.
    AQ_QuestDataManager()
    {
        m_nType = AQ_TYPE_QUEST_DATA_MANAGER;
    }
    // sub_455EC0 (deleting vf00 0x456810): only the base destructors.
    virtual ~AQ_QuestDataManager() {}                                       // 0

    // j_ServerFramework::COverlapJob::ReleaseId (0x455fd0): only the ID.
    virtual void ReleaseId()                                                // 2
    {
        COverlapJob::ReleaseId();
    }
    // AQ_QuestDataManager::vf06 (0x455fe0): m_szQuery on connection 0 without a return value;
    // false (logged) on a database error.
    virtual bool Execute();                                                 // 6
    // AQ_QuestDataManager::vf07 (0x456040) / vf08 (0x456080): the player m_dwOwnerID (slot 7)
    // gets the answer (slot 373). Always true.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    // nullsub_1 (0x66b100)
    virtual void OnPost() {}                                                // 9
    virtual void OnUnpost() {}                                              // 10

    // DB_quest_manage (0x455f50, operation in bl, job in esi, __stdcall): the owner task, the
    // values and the statement; an operation above 2 or a statement that does not fit is
    // asserted.
    void Init(BYTE byOp, DWORD dwOwnerID, DWORD dwCharID, DWORD_PTR dwQuestID);

public:
    DWORD   m_dwOwnerID;        // +028 the object ID of the player
    DWORD   m_dwCharID;         // +02C
    DWORD   m_dwQuestID;        // +030
    BYTE    m_byOp;             // +034 QUEST_MANAGE_OP_*
    char    m_szQuery[0x104];   // +035
};

C_ASSERT(FIELD_OFFSET(AQ_QuestDataManager, m_dwOwnerID) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_QuestDataManager, m_byOp) == 0x34);

C_ASSERT(FIELD_OFFSET(AQ_QuestDataManager, m_szQuery) == 0x35);

C_ASSERT(sizeof(AQ_QuestDataManager) == 0x13C);

AQ_JOB_POOL_DECL(AQ_QuestDataManager);
