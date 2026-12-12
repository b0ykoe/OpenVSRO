#include "SR_GameServer/AsyncQuery_SkillManager.h"

#include "SR_GameServer/AsyncQuery_CollectionBook.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjPC.h"

#include <strsafe.h>

AQ_JOB_POOL(AQ_SkillManager);

void AQ_SkillManager::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwOwnerID = 0;
}

BOOL AQ_SkillManager::Init(CGObjPC* pPC, int nOp, DWORD dwSkillID, DWORD_PTR dwValue)
{
    InitOwner();
    m_nType = AQ_TYPE_SKILL_MANAGER;
    m_dwOwnerID = pPC->m_dwGameID;
    m_dwSkillID = dwSkillID;
    m_nOp = nOp;
    m_dwValue = (DWORD)dwValue;
    if (StringCchPrintfA(m_szQuery, sizeof(m_szQuery), "exec _skill_manage %d, %d, %d, %d", nOp,
                         pPC->GetCharID(), dwSkillID, dwValue))
    {
        BSAssertFail();
        return FALSE;
    }
    return TRUE;
}

bool AQ_SkillManager::Execute()
{
    return AQ_ExecuteQuery28(m_szQuery);
}

bool AQ_SkillManager::OnComplete()
{
    CGObjChar* pChar = CGame::FindObjectByID(m_dwOwnerID);
    if (pChar)
        pChar->m_SkillBlock.OnSkillManage(m_nOp, TRUE, m_dwSkillID, m_dwValue);
    return true;
}

bool AQ_SkillManager::OnFail()
{
    CGObjChar* pChar = CGame::FindObjectByID(m_dwOwnerID);
    if (pChar)
        pChar->m_SkillBlock.OnSkillManage(m_nOp, FALSE, m_dwSkillID, m_dwValue);
    return true;
}
