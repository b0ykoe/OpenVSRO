#pragma once
#include "SR_GameServer/AsyncQuery_LogWriter.h"


class CGObjPC;

// AQ_SkillManager (vftable 0xAE46F4, 0xC40 bytes): runs _skill_manage for a skill of a player
// (the callers sub_59BFE0 / sub_59C4E0 / sub_59F8B0 / sub_59FD60); the answer goes to the skill
// block of the player (+0xA30).
class AQ_SkillManager : public AQ_Base
{
    AQ_JOB_PARTS(AQ_SkillManager)
public:
    // AQ_SkillManager::ctor (0x4590a0): nothing beyond the base (m_nType stays -1 until Init).
    AQ_SkillManager() {}
    // sub_459100 (deleting vf00 0x459040): only the base destructors.
    virtual ~AQ_SkillManager() {}                                           // 0

    // AQ_SkillManager::vf02 (0x458850): the ID and the owner.
    virtual void ReleaseId();                                               // 2
    // sub_44D270 (shared with AQ_CollectionBook): AQ_ExecuteQuery28(m_szQuery).
    virtual bool Execute();                                                 // 6
    // AQ_SkillManager::vf07 (0x458870) / vf08 (0x4588b0): the object m_dwOwnerID, when it
    // still exists, gets the answer in its skill block (CGCharSkillBlock::OnSkillManage with
    // 1 / 0). Always true.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    // nullsub_1 (0x66b100)
    virtual void OnPost() {}                                                // 9
    virtual void OnUnpost() {}                                              // 10

    // DB_skill_manage (0x4587a0, job in esi, player in eax, three values on the stack): the
    // owner task, type 4, the values and "exec _skill_manage op, CharID, skill, value". FALSE
    // (asserted) when the statement does not fit.
    BOOL Init(CGObjPC* pPC, int nOp, DWORD dwSkillID, DWORD_PTR dwValue);

public:
    char    m_szQuery[0xC00];   // +028
    DWORD   m_dwOwnerID;        // +C28 the object ID of the player
    int     m_nOp;              // +C2C the operation (CGCharSkillBlock::OnSkillManage)
    DWORD   m_dwSkillID;        // +C30 written as a DWORD into the answer
    DWORD   m_dwValue;          // +C34 written as a BYTE into the answer
    DWORD   m_adwC38[2];        // +C38 not used by the code of this part
};

C_ASSERT(FIELD_OFFSET(AQ_SkillManager, m_szQuery) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_SkillManager, m_dwOwnerID) == 0xC28);

C_ASSERT(FIELD_OFFSET(AQ_SkillManager, m_dwValue) == 0xC34);

C_ASSERT(sizeof(AQ_SkillManager) == 0xC40);

AQ_JOB_POOL_DECL(AQ_SkillManager);

