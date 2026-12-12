#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/WorldContextController.h"

#include <algorithm>
#include <list>
#include <string>

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "BSNet/NetEngineLog.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerFramework/ServerProcess.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/BattleArena.h"            // CBattleArenaManager::GetNPCFlags
#include "SR_GameServer/BattleArenaInfoPoint.h"
#include "SR_GameServer/TriggeredActor.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "SR_GameServer/SiegeFortressCommon.h"          // CSiegeFortressMgr::HasStruct
#include "SR_GameServer/SiegeFortressMgr.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GItem.h"                // GS21: CGItem slot 311, CGItem::SetPickOwner
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/GMsgFilterRule.h"
#include "SR_GameServer/GObjCOS.h"             // CGObjCOS::Despawn (the cart, slot 219)
#include "SR_GameServer/GObjStruct.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GStorageOP.h"
#include "SR_GameServer/GAvatarInventoryOP.h"
#include "SR_GameServer/GCOSInventoryOP.h"
#include "SR_GameServer/GChestOP.h"
#include "SR_GameServer/GGuildChestOP.h"
#include "SR_GameServer/GMagicCubeStorageOP.h"
#include "SR_GameServer/GNPCInventoryOP.h"
#include "SR_GameServer/GPCInventoryOP.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/FMarketManager.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ShardDB.h"

#include <winsock2.h>
#include <windows.h>
#include <vector>
#include "BSNet/IBSNet.h"
#include "Common/Framework/MassiveMsg.h"
#include "SR_GameServer/GCharAutoCommandActor.h"
#include "SR_GameServer/GObjMoverByCmd.h"          // Provided by GS20b (branch wt/gs20b)
#include "SR_GameServer/GObjPC_Party.h"        // CParty::SendChat
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/TrainingCamp.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/UserMsgDumpMgr.h"
#include "SR_GameServer/QuestManager.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/GObjMob.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/GCharAbnormalStatusMgr.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/GObjPC_2.h"
#include "SR_GameServer/GSkillObject.h"
#include "SR_GameServer/BattleArenaInfoFlag.h"    // IBindingOptionOP
#include "BSLib/DB/Database.h"
#include "SR_GameServer/GObjNPCNPC.h"             // CGObjNPCNPC::m_vecTalkMenu
#include "SR_GameServer/SkillData.h"

// GObjCharMsg.cpp: the message slots of CGObjChar (376 .. 385; 0x4B0D70 .. 0x4B22A2, with the
// chat text reader sub_4B16A0), the scheduler callbacks the constructor registers (0x4AC6B0 ..
// 0x4AC710) and the hwan bonus lookup of the reference data. The class is declared in GObjChar.h
// (GS25).

// The source file the CLAMP lines of the HP / MP setters name (GObjChar.h of the original).
static const char s_szGObjCharHeader[] =
    "d:\\work2005\\source\\silkroadonline\\server\\sr_gameserver\\GObjChar.h";

// The texts of the reduced recovery (CP949: the absorbed amount is reduced).
static const char s_szRecoverHP[] =
    "\xC8\xED\xBC\xF6\xB7\xAE\xB0\xA8\xBC\xD2 ( hp:%d->%d )";               // 0xAEBEC0

static const char s_szRecoverMP[] =
    "\xC8\xED\xBC\xF6\xB7\xAE\xB0\xA8\xBC\xD2 ( mp:%d->%d )";               // 0xAEBEDC

// The bonus kinds of the hwan levels.
enum
{
    HWAN_BONUS_DAMAGE   = 0x44414252,       // the parameters 174 .. 177 (decreased)
    HWAN_BONUS_SPEED    = 0x53504455,       // the speed parameters 23 / 24
};

// ---------------------------------------------------------------------------------------------
// CGObjChar: construction, reset, initialisation, release

// Record 0xADEB7C: name 0xAEBE20, size 0x1CA0, no factory, base CGObjMobile (0xADEBA4).
BS_IMPLEMENT_RUNTIME_CLASS(CGObjChar, NULL, NULL, &CGObjMobile::classCGObjMobile)

CGObjChar::CGObjChar()
{
    m_LastPlace.z = 0.0f;
    m_LastPlace.y = 0.0f;
    m_LastPlace.x = 0.0f;
    m_LastPlace.dw00 = 0;
    m_LastPlace.dw04 = 0;
    m_LastPlace.wRegionID = 0;
}

CGObjChar::~CGObjChar()
{
}

void CGObjChar::Reset()
{
    CGObjMobile::Reset();
    // The schedules are added again by every reset (Release clears them).
    m_Scheduler.Register(4.0f, this, &CGObjChar::OnSchedule4s);
    m_Scheduler.Register(5.0f, this, &CGObjChar::CheckLastPlace);
    m_Scheduler.Register(0.3f, this, &CGObjChar::UpdateStates);
    m_Scheduler.Register(0.3f, this, &CGObjChar::UpdateAsyncJobs);
    m_pCmdSource = NULL;
    m_nLastHP = 0;
    m_nLastMP = 0;
    m_dwLastAbnormal = 0;
    m_bySendAbnormal = 0;
    m_wDirty = 0;
    m_byRegenHP = 1;
    m_byRegenMP = 1;
    m_setInteractionPerGObj.clear();
    m_dwLastAttackerID = 0;
    m_bModified = FALSE;
    m_vecModifier.erase(m_vecModifier.begin(), m_vecModifier.end());
    // +0x04 of the last place is kept.
    m_LastPlace.x = 0.0f;
    m_LastPlace.y = 0.0f;
    m_LastPlace.dw00 = 0;
    m_LastPlace.z = 0.0f;
    m_LastPlace.wRegionID = 0;
    m_apBindingOptionOP[1] = NULL;
    m_apBindingOptionOP[2] = NULL;
    m_apBindingOptionOP[3] = NULL;
    m_Inventory.m_pOwner = this;
    m_AvatarInventory.m_pOwner = this;
}

BOOL CGObjChar::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                           DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObjMobile::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return FALSE;
    if (!CreateInventory(dwArg5))
        return FALSE;
    if (!CreateAvatarInventory(dwArg5))
        return FALSE;

    m_AsyncJobMgr.ResetTick();
    m_Param.Init(this);
    m_RelationMgr.Init(this);
    m_AbnormalStatus.Init(this);
    m_pLifeState[2] = 0xFF;
    SetMotionState(0, 0xFF, 0.0f);
    SetLifeState(0, 0xFF, 0.0f);
    m_AutoNavigator.SetOwner(this);
    m_AutoCommandActor.Init(this);

    if (IsPC() == 1)
    {
        m_Scheduler.Register(1.0f, this, &CGObjChar::OnSchedule1s);
        m_Scheduler.Register(60.0f, this, &CGObjChar::OnSchedule60s);
        m_Scheduler.Register(600.0f, this, &CGObjChar::OnSchedule600s);
        m_Scheduler.Register(10.0f, this, &CGObjChar::OnSchedule10s);
    }
    else if (IsSilkPet() == 1 || IsMercenary() == 1)
    {
        m_Scheduler.Register(30.0f, this, &CGObjChar::OnSchedule30s);
        if (IsSilkPet())
            m_Scheduler.Register(1.0f, this, &CGObjChar::OnSchedule1s);
    }
    else if (IsGoldPet())
    {
        m_Scheduler.Register(1.0f, this, &CGObjChar::OnSchedule1s);
    }
    else if (IsMonster() == 1)
    {
        m_Scheduler.Register(60.0f, this, &CGObjChar::OnSchedule60s);
        m_Scheduler.Register(1.0f, this, &CGObjChar::OnSchedule1s);
    }

    for (BYTE i = 1; i < 4; ++i)
        CreateBindingOptionOP(i);
    return TRUE;
}

void CGObjChar::Release()
{
    if (!g_pGame || !g_pShardDB)
        return;
    m_Inventory.Clear();
    m_AvatarInventory.Clear();
    if (m_pCmdSource)
    {
        m_pCmdSource->Destroy();
        m_pCmdSource = NULL;
    }
    m_AsyncJobMgr.Clear();
    m_Param.Reset();
    m_SkillBlock.Release();
    m_RelationMgr.Release();
    m_AbnormalStatus.Reset();
    m_AutoCommandActor.Release();
    m_AutoNavigator.Release();
    m_Scheduler.Clear();
    CGObjMobile::Release();
    m_Link.Unlink();
    m_vecModifier.clear();                                              // sub_4AB810
    for (BYTE i = 1; i < 4; ++i)
        ReleaseBindingOptionOP(i);
}

void CGObjChar::Update(float fElapsed)
{
    try
    {
        if ((GetMotionState() == 8 || GetMotionState() == 16) && IsMoving())
        {
            m_SkillBlock.UpdateCast();
            return;
        }

        // A moving character stops while its cast (+0x18 -> +8, BYTE +0x65) is of kind 2.
        Skill::sSkillActor* pCasting = m_SkillBlock.m_pCasting;
        if (IsMoving() && pCasting && pCasting->pData)
        {
            const RefSkill* pSkill = pCasting->pData->pSkill;
            if (pSkill && pSkill->Basic_Activity == 2)
                StopMove(GetMoveAngle(), 1);
        }
        if (IsPC() && m_pLifeState[4] != 1)
        {
            WORD wError;
            m_AutoCommandActor.Update(&wError);
            m_AutoNavigator.Update();
        }
        CGObjMobile::Update(fElapsed);
        m_Scheduler.Tick(fElapsed);
        if (m_wDirty)
        {
            SendVitalChange();
            m_wDirty = 0;
        }
    }
    catch (...)
    {
        WORD wRegionID;
        GetRegionID(&wRegionID);
        LogPrintf(0x2000001,
                  "[%s:%d-%f-%f-%f] update \xc7\xcf\xb4\xd9\xb0\xa1 \xb8\xc0\xb0\xa1\xb9\xf6\xb7\xc8"
                  "\xbe\xee!!", GetCharName(), wRegionID,
                  (double)GetPlace().x, (double)GetPlace().y,
                  (double)GetPlace().z);
        if (IsMonster() == 1)
            SetLifeState(3, 0xFF, 0.0f);
    }
}

// ---------------------------------------------------------------------------------------------
// The record, the parameters and the states

const char* CGObjChar::GetCharName()
{
    return GetCharRecord()->GetName();
}

BYTE CGObjChar::GetMotionState()
{
    return m_pLifeState[2];
}

BYTE CGObjChar::GetBodyMode()
{
    return m_pLifeState[3];
}

float CGObjChar::GetParam(WORD wParam)
{
    return GetRefParam(wParam);
}

int CGObjChar::GetCurHP()
{
    return GetCharRecord()->GetHP();
}

int CGObjChar::GetCurMP()
{
    return GetCharRecord()->GetMP();
}

int CGObjChar::GetMaxHP()
{
    return (int)GetRefParam(3);
}

int CGObjChar::GetMaxMP()
{
    return (int)GetRefParam(4);
}

BYTE CGObjChar::GetLevel()
{
    return (BYTE)(int)GetRefParam(0);
}

int CGObjChar::GetRefObjDword250()
{
    return GetCharRecord()->GetRefObjDword250();
}

BYTE CGObjChar::GetGender()
{
    return ((RefObjChar*)m_pRecord->m_pRefObj)->CharGender;
}

WORD CGObjChar::GetBCRadius()
{
    CInstanceObj* pRecord = m_pRecord;
    if (!pRecord->m_pRefObj)
        BSAssertFail();
    return pRecord->m_pRefObj->BCRadius;
}

BOOL CGObjChar::OffsetExpPoint(int nArg1, DWORD_PTR dwValue, int nArg3, int nArg4, int nArg5,
                               INT_PTR nArg6)
{
    // Returns what the assert leaves in eax.
    BSAssertFail();
    return FALSE;
}

void CGObjChar::SetCurHP(int nHP)
{
    if (GetMaxHP() < 0)
    {
        NetEngineLog(0x2000001, "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                     0.0, (double)GetMaxHP(), s_szGObjCharHeader, 364);
        nHP = 0;
    }
    else if (nHP < 0)
    {
        GetCharRecord()->SetHP(0);
        return;
    }
    if (nHP >= GetMaxHP())
        nHP = GetMaxHP();
    GetCharRecord()->SetHP(nHP);
}

void CGObjChar::SetCurMP(int nMP)
{
    if (GetMaxMP() < 0)
    {
        NetEngineLog(0x2000001, "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                     0.0, (double)GetMaxMP(), s_szGObjCharHeader, 369);
        nMP = 0;
    }
    else if (nMP < 0)
    {
        GetCharRecord()->SetMP(0);
        return;
    }
    if (nMP >= GetMaxMP())
        nMP = GetMaxMP();
    GetCharRecord()->SetMP(nMP);
}

WORD CGObjChar::OffsetHPMP(int nHP, int nMP, WORD wFlags)
{
    if (GetLifeState() != 1 || (!nHP && !nMP))
        return 0;

    BOOL bChanged = FALSE;
    if (nHP)
    {
        int nNew = GetCurHP() + nHP;
        int nMax = GetMaxHP();
        if (GetCurHP() != nMax)
            m_nLastHP = GetCurHP();
        SetCurHP(nNew);
        if (m_nLastHP != GetCurHP())
            bChanged = TRUE;
    }
    if (nMP)
    {
        int nNew = GetCurMP() + nMP;
        int nMax = GetMaxMP();
        if (GetCurMP() != nMax)
            m_nLastMP = GetCurMP();
        SetCurMP(nNew);
        if (m_nLastMP != GetCurMP())
            bChanged = TRUE;
    }
    if (!bChanged)
        return 0;
    m_wDirty |= wFlags;
    return wFlags;
}

WORD CGObjChar::Recover(int nHP, int nMP, WORD wFlags)
{
    int nNewHP = nHP;
    if (nHP)
    {
        nNewHP = (int)((1.0 - GetRefParam(143) / 100.0) * nHP);
        if (nHP != nNewHP)
            OutputChatMsg(s_szRecoverHP, nHP, nNewHP);
    }
    int nNewMP = nMP;
    if (nMP)
    {
        nNewMP = (int)((1.0 - GetRefParam(144) / 100.0) * nMP);
        if (nMP != nNewMP)
            OutputChatMsg(s_szRecoverMP, nMP, nNewMP);
    }
    if (nNewHP < 0)
        nNewHP = 0;
    if (nNewMP < 0)
        nNewMP = 0;
    return OffsetHPMP(nNewHP, nNewMP, wFlags);
}

BOOL CGObjChar::ConsumeHpMp(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3)
{
    int nHP = (int)dwArg1;
    if (nHP >= 0)
    {
        // A character is never brought below 1 HP by a consumption.
        if (nHP >= GetCurHP() && nHP)
            nHP = GetCurHP() - 1;
    }
    else
    {
        nHP = 0;
    }
    int nMP = (int)dwArg2;
    if (nMP < 0)
        nMP = 0;
    return OffsetHPMP(-nHP, -nMP, (WORD)dwArg3);
}

BYTE CGObjChar::SetLifeState(BYTE byState, BYTE byArg2, float fTime)
{
    BYTE byCur = GetLifeState();
    if (byState == byCur)
        return byCur;

    if ((byCur == 2 && byState == 1) || (byCur == 1 && byState == 2))
        SendStateChange(0, byState);
    if (byState == 2 || byState == 3)
    {
        // Dead (2) or gone (3): what the source has queued is handled.
        if (m_pCmdSource)
            m_pCmdSource->ProcessCmds();
    }
    return CGObjMobile::SetLifeState(byState, byArg2, fTime);
}

void CGObjChar::SendStateChange(int nKind, BYTE byValue)
{
    if (!m_pCmdSource)
        return;
    CMsg* pMsg = GameMsg_Alloc(0x30BF);
    BYTE byKind;
    if (nKind == 4 && byValue == 1)
    {
        byKind = 4;
        pMsg->WriteBytes(&m_dwGameID, 4);
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&byValue, 1);
        pMsg->WriteBytes(&m_pLifeState[5], 1);
    }
    else
    {
        byKind = (BYTE)nKind;
        pMsg->WriteBytes(&m_dwGameID, 4);
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&byValue, 1);
    }
    SendToRegion(this, pMsg);
}

BYTE CGObjChar::SendVitalChange()
{
    BYTE byChanged = 0;
    if (m_nLastHP != GetCurHP())
    {
        byChanged = 1;
        m_nLastHP = GetCurHP();
    }
    if (m_nLastMP != GetCurMP())
    {
        byChanged |= 2;
        m_nLastMP = GetCurMP();
    }
    if (m_bySendAbnormal || m_dwLastAbnormal != m_AbnormalStatus.m_dwMask)
    {
        m_bySendAbnormal = 0;
        byChanged |= 4;
        m_dwLastAbnormal = m_AbnormalStatus.m_dwMask;
    }
    if (!byChanged)
        return byChanged;

    BYTE byMode = 0;
    if (IsMonsterType5())
    {
        const CGObjNPC* pNPC = static_cast<const CGObjNPC*>(this);
        if ((pNPC->m_byNPCFlags & 4) && pNPC->m_bySpecialKind == 1)
            byMode = 1;
    }
    else
    {
        NotifyRelations(2);
    }
    if (GetCurHP() == 0 && m_AbnormalStatus.m_dwMask != 0)
    {
        byMode = 5;
    }
    else
    {
        if (byChanged & 4)
            byMode |= 4;
        if (!byMode)
            return byChanged;
    }
    CMsg* pMsg = GameMsg_Alloc(0x3057);
    pMsg->WriteBytes(&m_dwGameID, 4);
    pMsg->WriteBytes(&m_wDirty, 2);
    WriteVitalInfo(byMode, pMsg);
    SendToRegion(this, pMsg);
    return byChanged;
}

// ---------------------------------------------------------------------------------------------
// The command source

BOOL CGObjChar::SetCmdSource(CCmdSource* pSource)
{
    if (m_pCmdSource)
    {
        BSAssertFail();
        return FALSE;
    }
    m_pCmdSource = pSource;
    return pSource != NULL;
}

void CGObjChar::SetChangeObjActiveState()
{
    if (m_pCmdSource && !IsPC())
        m_pCmdSource->OnEvent(15, 0, 0);
}

void CGObjChar::PumpCmds()
{
    if (!m_pCmdSource)
        return;
    CMsg* pMsg = NULL;
    try
    {
        while (m_pCmdSource->m_CmdQue.Pop(pMsg) == 1)
        {
            g_dwLatestProcessedMsgID = pMsg->GetOpcode();
            if (m_pLifeState[4] == 1)
            {
                OnCmd(pMsg);
                pMsg->SkipRemaining();
            }
            else if (FilterMsg(pMsg) == 1)
            {
                DispatchMsg(pMsg);
            }
            else
            {
                pMsg->SkipRemaining();
            }
            ServerFramework::CheckMsgFullyConsumed(pMsg);
            m_pCmdSource->ReleaseCmdMsg(pMsg);
        }
    }
    catch (...)
    {
        if (pMsg)
        {
            pMsg->SkipRemaining();
            m_pCmdSource->ReleaseCmdMsg(pMsg);
        }
        SetLifeState(3, 0xFF, 0.0f);
        if (IsPC() == 1)
        {
            CGObjCOS* pCart = static_cast<CGObjPC*>(this)->m_COSManager.GetCart();
            if (pCart)
            {
                pCart->Despawn();
                LogPrintf(0x2000001, "It has been detected to abuse trade (char_name: %s)",
                          GetCharName());
            }
            (static_cast<CGObjPC*>(this))->Disconnect(4);
        }
    }
}

void CGObjPC::PumpNetMsg()
{
    ((CGObjChar*)GObj_Cast(this))->PumpCmds();
}

// ---------------------------------------------------------------------------------------------
// The slots of CGObjChar

void CGObjChar::OnRelationNotify(CGObjChar* pChar, DWORD dwFlags)
{
    if (IsPC() != 1)
        BSAssertFail();
    if (dwFlags & 2)
    {
        // A COS only for its owner.
        // BUG(GS-490): a player returns here, so bit 0 (the position) is never sent for it.
        if (pChar->IsPC() == 1)
            return;
        if (pChar->IsCOS() == 1 && static_cast<CGObjCOS*>(pChar)->GetOwner() != this)
            return;
        CMsg* pMsg = AllocMsgForPeer(0x3057);
        DWORD dwGameID = pChar->m_dwGameID;
        DWORD dwDirty = pChar->m_wDirty;
        pMsg->WriteBytes(&dwGameID, 4);
        pMsg->WriteBytes(&dwDirty, 2);
        pChar->WriteVitalInfo(7, pMsg);
        SendMsgToPeer(pMsg);
    }
    if (dwFlags & 1)
    {
        if (pChar->IsChar() && IsPC())
        {
            CMsg* pMsg = AllocMsgForPeer(0x3028);
            pChar->WritePositionAndID(pMsg);
            SendMsgToPeer(pMsg);
        }
    }
}

INT_PTR CGObjChar::TakeDamage(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        // Returns what the assert leaves in eax.
        BSAssertFail();
        return 0;
    }
    return static_cast<CWorldContextController*>(pController)->TakeDamage(this, nArg1, nArg2, nArg3, nArg4, nArg5);
}

void CGObjChar::Despawn()
{
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        BSAssertFail();
        return;
    }
    static_cast<CWorldContextController*>(pController)->Die(this);
}

int CGObjChar::CheckAttackable(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        BSAssertFail();
        return 0;
    }
    return static_cast<CWorldContextController*>(pController)->CheckAttackable(this, nArg1, nArg2, nArg3);
}

int CGObjChar::CallController3(INT_PTR nArg)
{
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        BSAssertFail();
        return 0;
    }
    return static_cast<CWorldContextController*>(pController)->IsEnemy(this, nArg);
}

int CGObjChar::IsEnemy(INT_PTR nArg, BYTE byValue)
{
    m_byAllowFilter = byValue;
    int nResult = CallController3(nArg);
    m_byAllowFilter = 1;
    return nResult;
}

void CGObjChar::BackupDB(INT_PTR nArg1, int nArg2, DWORD dwGameID)
{
    // nArg1: the list of the statements (std::list<std::string>*).
    std::list<std::string>* pList = (std::list<std::string>*)nArg1;
    if (!GetID64())
        return;
    if (dwGameID && m_dwGameID != dwGameID)
        return;
    if (IsCOS() || IsPC())
    {
        std::string strQuery;
        if (m_pRecord->BuildUpdate(strQuery, -1) == 1 && strQuery.size() != 0)
            pList->push_back(strQuery);                                 // sub_408870
    }
    else
    {
        LogPrintf(0x1000000,
                  "Trying to DB Backup that is neither PC nor COS. [RefID: %d, Name: %s]",
                  GetRefObjID(), GetCharName());
    }
}

void CGObjChar::NotifyRelations(DWORD dwFlags)
{
    m_RelationMgr.Notify(dwFlags);
}

void CGObjChar::SetRegionLink(void* pLink, DWORD dwArg2)
{
    m_pRegionLink = pLink;
    NotifyRelations(1);
}

BOOL CGObjChar::IsInShareRange(CGObj* pObj1, CGObj* pObj2)
{
    GOBJ_POSITION pos1;
    GOBJ_POSITION pos2;
    const GOBJ_POSITION* pWorld1 = pObj1->GetWorldID(&pos1);
    const GOBJ_POSITION* pWorld2 = pObj2->GetWorldID(&pos2);
    if (*(const DWORD*)pWorld1 != *(const DWORD*)pWorld2)
        return FALSE;

    const GOBJ_PLACE& place2 = pObj2->GetPlace();
    const GOBJ_PLACE& place1 = pObj1->GetPlace();
    Vector3 vTo = { place2.x, place2.y, place2.z };
    Vector3 vFrom = { place1.x, place1.y, place1.z };
    WORD wRegion2;
    WORD wRegion1;
    const WORD* pwRegion2 = pObj2->GetRegionID(&wRegion2);
    const WORD* pwRegion1 = pObj1->GetRegionID(&wRegion1);
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &vFrom, &vTo, pwRegion1, pwRegion2);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x + vOffset.z * vOffset.z;
    return sqrt(fSquare) <= 1000.0;
}

BYTE CGObjChar::NextShareIndex(BYTE byIndex, BYTE byCount)
{
    BYTE byNext = byIndex + 1;
    if (byNext == byCount)
        byNext = 0;
    return byNext;
}

int CGObjChar::OffsetItemDurability(DWORD dwArg1, DWORD dwArg2)
{
    BSAssertFail();
    return 0;
}

void CGObjChar::StorageOperation(DWORD_PTR dwArg1)
{
    BSAssertFail();
}

void CGObjChar::SetAsyncQueryPending(BYTE byValue)
{
    if (byValue != m_pLifeState[4])
        m_pLifeState[4] = byValue;
    if (byValue == 1 && m_pCmdSource)
        m_pCmdSource->ProcessCmds();
}

void CGObjChar::SetMotionState(BYTE byState, BYTE byNext, float fTime)
{
    BYTE* pLifeState = m_pLifeState;
    if (pLifeState[2] == byState && byNext == 0xFF)
        return;
    if (!byState)
    {
        // A restricting abnormal state replaces "standing".
        BYTE byRestrict = GetRestrictState();
        if (byRestrict != 21)
            byState = byRestrict;
    }
    pLifeState[2] = byState;
    if (IsPC())
    {
        float fValue = (byState == 4) ? 8.0f : 0.8f;
        m_Param.Set(25, 0, 2, fValue);
        m_Param.Set(26, 0, 2, fValue);
    }
    if (byNext != 0xFF && fTime > 0.0f)
    {
        if (byNext >= 21)
            BSAssertFail();
        AJStateChanger* pJob = AJStateChanger::New(this);
        pJob->m_fTimer = fTime;
        pJob->m_byType = AJ_STATE_SLOT343;
        pJob->m_byValue = byNext;
        pJob->m_nTarget = 0;
        pJob->m_pTarget = NULL;
        m_AsyncJobMgr.AddJob(pJob);
    }
}

void CGObjChar::InitParams()
{
    LoadRefParams(1);
    m_Param.Update();
    UpdateSpeed();
}

void CGObjChar::StopActions(BYTE byValue)
{
    if (IsMoving())
        StopMove(GetMoveAngle(), 1);
    if (IsPC())
    {
        m_AutoCommandActor.Stop(1);
        m_AutoNavigator.Stop(1);
    }
    if (byValue)
        m_SkillBlock.StopAll();
    else
        m_SkillBlock.Stop(0);
}

CGItem* CGObjChar::GetInventoryItem(int nSlot)
{
    return m_Inventory.GetItem(nSlot);
}

BOOL CGObjChar::InventoryHasItem()
{
    return m_Inventory.ItemExists(0);
}

CGItem* CGObjChar::GetAvatarInventoryItem(int nSlot)
{
    return m_AvatarInventory.GetItem(nSlot);
}

BOOL CGObjChar::AvatarInventoryHasItem()
{
    return m_AvatarInventory.ItemExists(0);
}

BOOL CGObjChar::IsCasting()
{
    return m_SkillBlock.m_pCasting || m_SkillBlock.m_pStoneBuff;
}

void CGObjChar::SaveLastPlace()
{
    m_LastPlace = GetPlace();
}

void CGObjChar::BroadcastPosition()
{
    SaveLastPlace();
    CMsg* pMsg = GameMsg_Alloc(0x3028);
    WritePositionAndID(pMsg);
    SendToRegion(this, pMsg);
}

BOOL CGObjChar::EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2, float f,
                           DWORD dwFlag)
{
    BOOL bResult = CGObj::EnterWorld(dwWorldRegion, place, place2, f, dwFlag);
    if (bResult == 1)
        SaveLastPlace();
    return bResult;
}

void CGObjChar::PostInitialize()
{
    CGObjMobile::PostInitialize();
    m_nLastHP = GetCurHP();
    m_nLastMP = GetCurMP();
}

void CGObjChar::ReleaseRelations()
{
    CPublisher::ObserverSet& set = m_RelationMgr.m_Publisher.m_setObservers;
    for (CPublisher::ObserverSet::iterator it = set.begin(); it != set.end(); ++it)
    {
        CGObjChar* pChar = (*it)->m_pOwner;
        if (pChar)
            pChar->StopActions(0);
    }
    m_RelationMgr.Reset();
}

BOOL CGObjChar::SetAvailableInteractionPerGObj(DWORD dwArg1)
{
    BYTE byKind = (BYTE)dwArg1;
    if (m_setInteractionPerGObj.find(byKind) == m_setInteractionPerGObj.end())
        m_setInteractionPerGObj.insert(byKind);
    // The original returns what the find / insert leaves in eax.
    return TRUE;
}

int CGObjChar::Zoe(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4)
{
    DWORD dwFlags = (dwArg3 & 0xFFFFFF) | ((((BYTE)dwArg1 << 6) | (BYTE)dwArg2) << 24);
    return m_SkillBlock.Roll((int)dwArg4, dwFlags);
}

void CGObjChar::StopMove(float fAngle, int nArg2)
{
    if (!IsMoving())
        return;
    CGObjMobile::StopMove(fAngle, 1);
    if (nArg2 && (!IsPC() || !IsRiding()))
    {
        CMsg* pMsg = GameMsg_Alloc(0xB023);
        pMsg->WriteBytes(&m_dwGameID, 4);
        WritePosition(pMsg);
        SendToRegion(this, pMsg);
    }
    SaveLastPlace();
    if (GetMotionState() == 2 || GetMotionState() == 3)
        SetMotionState(0, 0xFF, 0.0f);
    if (m_pCmdSource && !IsPC())
        m_pCmdSource->OnEvent(8, 0, 0);
}

void CGObjChar::SetSpeedMode(BYTE byMode)
{
    CGObjMobile::SetSpeedMode(byMode);
    if (IsMoving() == 1)
        SetMotionState((byMode != 0) + 2, 0xFF, 0.0f);
    UpdateSpeed();
}

void CGObjChar::UpdateSpeed()
{
    BOOL bRiding;
    if (IsPC() && IsRiding())
    {
        // Riding: the speeds of the ridden object (the player's m_COSManager), not sent.
        CGObjChar* pRide = static_cast<CGObjPC*>(this)->m_COSManager.GetRide();
        bRiding = TRUE;
        if (!pRide)
        {
            BSAssertFail();
            return;
        }
        m_fWalkSpeed = pRide->m_fWalkSpeed;
        m_fRunSpeed = pRide->m_fRunSpeed;
    }
    else
    {
        bRiding = FALSE;
        if (IsPC() && static_cast<CGObjPC*>(this)->m_Transform.bFixedSpeed == 1)
        {
            m_fWalkSpeed = static_cast<CGObjPC*>(this)->m_Transform.fWalkSpeed;
            m_fRunSpeed = static_cast<CGObjPC*>(this)->m_Transform.fRunSpeed;
        }
        else
        {
            m_fWalkSpeed = GetRefParam(23);
            m_fRunSpeed = GetRefParam(24);
        }
    }
    SetCurrentSpeed(m_Move.bySpeedMode);
    if (!bRiding)
    {
        CMsg* pMsg = GameMsg_Alloc(0x30D0);
        pMsg->WriteBytes(&m_dwGameID, 4);
        pMsg->WriteBytes(&m_fWalkSpeed, 4);
        pMsg->WriteBytes(&m_fRunSpeed, 4);
        SendToRegion(this, pMsg);
    }
}

void CGObjChar::SendParam140()
{
    CMsg* pMsg = GameMsg_Alloc(0x3200);
    float fValue = GetParam(140);
    pMsg->WriteBytes(&m_dwGameID, 4);
    pMsg->WriteBytes(&fValue, 4);
    SendToRegion(this, pMsg);
}

BYTE CGObjChar::ReadMoveState(CMsg* pMsg)
{
    return CGObjMobile::ReadMoveState(pMsg);
}

void CGObjChar::WriteMoveState(CMsg* pMsg, BYTE byValue)
{
    CGObjMobile::WriteMoveState(pMsg, byValue);
}

void CGObjChar::WriteStateToStream(CByteStream* pStream, int nMode)
{
    CGObjMobile::WriteStateToStream(pStream, nMode);
    float fWalk;
    float fRun;
    if (IsPC() && static_cast<CGObjPC*>(this)->m_Transform.bFixedSpeed == 1)
    {
        fWalk = static_cast<CGObjPC*>(this)->m_Transform.fWalkSpeed;
        fRun = static_cast<CGObjPC*>(this)->m_Transform.fRunSpeed;
    }
    else
    {
        fWalk = GetRefParam(23);
        fRun = GetRefParam(24);
    }
    const BYTE* pLifeState = m_pLifeState;
    float fParam140 = GetRefParam(140);
    pStream->Write<BYTE>(pLifeState[0]);
    pStream->Write<BYTE>(pLifeState[1]);
    pStream->Write<BYTE>(pLifeState[2]);
    pStream->Write<BYTE>(pLifeState[3]);
    pStream->Write<float>(fWalk);                                       // sub_4AC470
    pStream->Write<float>(fRun);
    pStream->Write<float>(fParam140);
    m_SkillBlock.WriteToStream(pStream, nMode);
}

int CGObjChar::FilterMsg(CMsg* pMsg)
{
    if (!g_pGMsgFilter)
        BSAssertFail();
    return g_pGMsgFilter->Filter(pMsg, this);
}

void CGObjChar::LinkClass()
{
    m_Link.Link();
}

void CGObjChar::OnRemoveRequested()
{
    if (IsMonster() && static_cast<CGObjMob*>(this)->Sub4C2700())
        static_cast<CGObjMob*>(this)->Sub4C2730();
    m_Link.Unlink();
}

int CGObjChar::OnTownGuardCreated()
{
    m_Link.Link();
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The hwan level

BOOL CGObjChar::UpdateHwanLevel(DWORD dwArg1)
{
    BYTE byLevel = (BYTE)dwArg1;
    m_byHwanLevel = byLevel;
    SetRecordHwanLevel(byLevel);
    SendHwanLevel(byLevel);
    // The original returns what the message send leaves in eax.
    return TRUE;
}

void CGObjChar::SetRecordHwanLevel(BYTE byLevel)
{
    CReferenceData* pRefData = g_pGameReferenceData;
    if (!pRefData)
    {
        BSAssertFail();
        pRefData = g_pGameReferenceData;
    }
    if (m_byHwanLevel > pRefData->GetHwanLevelCount())
        BSAssertFail();
    std::string strQuery;
    CInstancePC* pRecord = (CInstancePC*)m_pRecord;
    DBRecord_SetColumn(pRecord, CInstancePC::s_TableInfo, pRecord->HwanLevel, byLevel, 13);
    m_pRecord->BuildUpdate(strQuery, 13);
    AQ_BrutalQuery::Post(strQuery);
}

void CGObjChar::SendHwanLevel(BYTE byLevel)
{
    if (!m_pCmdSource)
        return;
    CMsg* pMsg = GameMsg_Alloc(0x30DF);
    pMsg->WriteBytes(&m_dwGameID, 4);
    pMsg->WriteBytes(&byLevel, 1);
    SendToRegion(this, pMsg);
}

void CGObjChar::ApplyHwanBonus(DWORD dwKind, float fValue)
{
    if (dwKind == HWAN_BONUS_DAMAGE)
    {
        float fNegative = -fValue;
        m_Param.Set(174, 2, 3, fNegative);
        m_Param.Set(175, 2, 3, fNegative);
        m_Param.Set(176, 2, 3, fNegative);
        m_Param.Set(177, 2, 3, fNegative);
    }
    else if (dwKind == HWAN_BONUS_SPEED)
    {
        m_Param.Set(23, 3, 0, fValue);
        m_Param.Set(24, 3, 0, fValue);
    }
    UpdateSpeed();                                                      // sub_4AB030
}

void CGObjChar::RemoveHwanBonus(DWORD dwKind)
{
    if (dwKind == HWAN_BONUS_DAMAGE)
    {
        m_Param.Remove(174, 3);
        m_Param.Remove(175, 3);
        m_Param.Remove(176, 3);
        m_Param.Remove(177, 3);
    }
    else if (dwKind == HWAN_BONUS_SPEED)
    {
        m_Param.Set(23, 3, 0, 100.0f);
        m_Param.Set(24, 3, 0, 100.0f);
        UpdateSpeed();
    }
}

BOOL CGObjChar::SetBodyMode(BYTE byArg1, BYTE byArg2, float fArg3, DWORD dwArg4)
{
    BYTE byMode = byArg1;
    BYTE byNext = byArg2;
    BYTE byFlag = (BYTE)dwArg4;
    BYTE* pLifeState = m_pLifeState;
    if (pLifeState[3] != byMode && IsPC())
    {
        if (byMode == 1)
        {
            if (pLifeState[3] != 1)
            {
                // Into the hwan mode: the bonuses of the level.
                const std::vector<GOBJ_HWAN_BONUS>* pBonus = GetSingleton_CGameReferenceData()->GetHwanBonus(m_byHwanLevel);
                for (std::vector<GOBJ_HWAN_BONUS>::const_iterator it = pBonus->begin();
                     it != pBonus->end(); ++it)
                {
                    ApplyHwanBonus(it->dwKind, (float)it->byValue);
                }
            }
        }
        else if (pLifeState[3] == 1)
        {
            // Out of the hwan mode.
            if (!g_pGameReferenceData)
                BSAssertFail();
            const std::vector<GOBJ_HWAN_BONUS>* pBonus = g_pGameReferenceData->GetHwanBonus(m_byHwanLevel);
            for (std::vector<GOBJ_HWAN_BONUS>::const_iterator it = pBonus->begin();
                 it != pBonus->end(); ++it)
            {
                RemoveHwanBonus(it->dwKind);
            }
        }
    }
    if (byMode == 1 && byFlag == 1)
        m_Param.Set(189, 0, 3, 0.3f);
    if (m_pLifeState[5] == 1 && byFlag != 1)
        m_Param.Remove(189, 3);
    pLifeState = m_pLifeState;
    if (byMode != pLifeState[3] || pLifeState[5] != byFlag)
    {
        pLifeState[5] = byFlag;
        SendStateChange(4, byMode);
    }
    m_pLifeState[3] = byMode;
    if (IsPC() && !m_EventHandlers.IsEventBlocked(1, 27))
    {
        CGameEventArg arg;
        arg.WritePtr(this);
        m_EventHandlers.Fire(1, 27, &arg);
    }
    if (byNext != 0xFF && fArg3 > 0.0f)
    {
        if (byNext >= 8)
            BSAssertFail();
        AJStateChanger* pJob = AJStateChanger::New(this);
        pJob->m_fTimer = fArg3;
        pJob->m_byValue = byNext;
        pJob->m_byType = AJ_STATE_SLOT198;
        pJob->m_nTarget = 0;
        pJob->m_pTarget = NULL;
        m_AsyncJobMgr.AddJob(pJob);
    }
    // The original returns what the last call leaves in eax.
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// The restricting abnormal states (GMsgFilter.h)

BOOL CGObjChar::IsFrozenState()
{
    return (m_AbnormalStatus.m_dwMask & 1) != 0 && m_AbnormalStatus.m_aStatus[0].byActive;
}

BOOL CGObjChar::IsStatus14State()
{
    return (m_AbnormalStatus.m_dwMask & 0x4000) != 0 && m_AbnormalStatus.m_aStatus[14].byActive;
}

BOOL CGObjChar::IsStatus6State()
{
    return (m_AbnormalStatus.m_dwMask & 0x40) != 0 && m_AbnormalStatus.m_aStatus[6].byActive;
}

BYTE CGObjChar::GetRestrictState()
{
    if (IsFrozenState())
        return 10;
    if (IsStatus14State())
        return 9;
    return IsStatus6State() ? 19 : 21;
}

// ---------------------------------------------------------------------------------------------
// The schedules

void CGObjChar::UpdateAsyncJobs()
{
    m_AsyncJobMgr.Update();
}

void CGObjChar::CheckLastPlace()
{
    if (IsPC() && IsRiding())
        return;
    if (GetLifeState() != 1)
        return;
    if (!IsMoving())
    {
        const GOBJ_PLACE& place = GetPlace();
        Vector3 vOffset;
        vOffset.x = m_LastPlace.x - place.x;
        vOffset.y = m_LastPlace.y - place.y;
        vOffset.z = m_LastPlace.z - place.z;
        if (m_LastPlace.wRegionID != place.wRegionID || vOffset.Length() > 10.0f)
            BroadcastPosition();
    }
    else if (m_Move.byType == GOBJ_MOVE_BY_CMD && IsAwayFromLastPlace(100.0f) == 1)
    {
        BroadcastPosition();
    }
}

BOOL CGObjChar::IsAwayFromLastPlace(float fDist)
{
    const GOBJ_PLACE& place = GetPlace();
    Vector3 vFrom = { place.x, place.y, place.z };
    WORD wRegionID;
    const WORD* pwRegionID = GetRegionID(&wRegionID);
    Vector3 vOffset;
    RegionID::GetOffsetChecked(&vOffset, &m_LastPlace.pos, &vFrom, pwRegionID,
                            &m_LastPlace.wRegionID);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x + vOffset.z * vOffset.z;
    return fDist < sqrt(fSquare);
}

void CGObjChar::UpdateStates()
{
    if (!m_byInUse)
    {
        LogPrintf(0x2000001, "[ObjChar] Valid Error!!!");
        return;
    }
    m_SkillBlock.Update();
    try
    {
        m_AbnormalStatus.Update();
    }
    catch (...)
    {
        LogPrintf(0x2000001,
                  "[%s:%d]\xbb\xf3\xc5\xc2\xc0\xcc\xbb\xf3 update\xc7\xcf\xb4\xd9\xb0\xa1 \xb8\xc0\xb0"
                  "\xa1\xbc\xad(\xbe\xc6\xb8\xb6\xb5\xb5 m_pOwner\xb0\xa1 invalid\xb0\xda\xc1\xf6) \xb0"
                  "\xad\xc1\xa6 logout\xbd\xc3\xc5\xb2\xb4\xd9!",
                  GetCharName(), m_AbnormalStatus.m_dwMask);
        if (IsMonster() == 1)
            SetLifeState(3, 0xFF, 0.0f);
        else if (IsPC() == 1)
            (static_cast<CGObjPC*>(this))->Disconnect(4);
    }
}

// 0x4AA5A0 (LINKGAP pass 3): mov al, [eax+1C58h].
BYTE CGObjChar::GetHwanLevel()
{
    return m_byHwanLevel;
}

// ---------------------------------------------------------------------------------------------
// The modifiers and the binding option operators

void CGObjChar::SetModifier(BOOL bAdd, void* pObj)
{
    if (!pObj)
        return;
    std::vector<void*>& vec = m_vecModifier;
    if (m_bModified)
    {
        std::vector<void*>::iterator it = std::find(vec.begin(), vec.end(), pObj); // sub_4AC4C0
        if (bAdd)
        {
            if (it != vec.end())
                return;
            vec.push_back(pObj);                                        // sub_4AB760
        }
        else
        {
            if (it == vec.end())
                return;
            vec.erase(it);
        }
        RecalcModifiers();
    }
    else if (!bAdd)
    {
        vec.clear();                                                    // sub_4AB810
    }
    else
    {
        vec.push_back(pObj);
        m_bModified = TRUE;
        RecalcModifiers();
    }
}

void CGObjChar::RecalcModifiers()
{
    if (m_vecModifier.empty())
    {
        m_bModified = FALSE;
        m_dwModifierMask = 0;
        m_dwModifierMax = 0;
        return;
    }
    DWORD dwMask = 0;
    DWORD dwMax = 0;
    for (std::vector<void*>::iterator it = m_vecModifier.begin(); it != m_vecModifier.end(); ++it)
    {
        // The parameter +0x304 of the skill: { mask, level }.
        const DWORD* pModifier = ((const RefSkill*)*it)->ParamValueAt(0x304);
        if (pModifier)
        {
            dwMask |= pModifier[0];
            if (dwMax < pModifier[1])
                dwMax = pModifier[1];
        }
    }
    m_dwModifierMask = dwMask;
    m_dwModifierMax = dwMax;
}

void CGObjChar::CreateBindingOptionOP(BYTE byIndex)
{
    if (m_apBindingOptionOP[byIndex])
    {
        BSAssertFail();
        return;
    }
    switch (byIndex)
    {
    case 1:
        m_apBindingOptionOP[byIndex] = BindingOptionOP_New1();
        break;
    case 2:
        m_apBindingOptionOP[byIndex] = BindingOptionOP_New2();
        break;
    case 3:
        m_apBindingOptionOP[byIndex] = BindingOptionOP_New3();
        break;
    default:
        BSAssertFail();
        break;
    }
}

void CGObjChar::ReleaseBindingOptionOP(BYTE byIndex)
{
    IBindingOptionOP*& pOP = m_apBindingOptionOP[byIndex];
    if (pOP)
    {
        pOP->Release();
        pOP = NULL;
    }
}

IBindingOptionOP* CGObjChar::GetBindingOptionOP(int nIndex)
{
    IBindingOptionOP* pOP = m_apBindingOptionOP[nIndex];
    if (!pOP)
    {
        BSAssertFail();
        LogPrintf(0x2000000, "## %s, %s, %d ## Magic Option operator[%d] is NULL!!",
                  "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GObjChar.cpp",
                  "CGObjChar::GetBindingOptionOP", 3860, nIndex);
        return NULL;
    }
    return pOP;
}

// ---------------------------------------------------------------------------------------------
// Helpers of the other parts

void CGItem::SetCreaterName(const char* pszName)
{
    std::string strName(pszName, strlen(pszName));
    GetRecord()->SetColumn(&InstanceItemData::CreaterName, strName);                         // sub_42FC40
}

// The static storage operators (GObjChar.h): initialised in .data (the vftable, the rest 0), no
// dynamic initializer; this .obj's data block (after the header strings 0xC66A60 / 0xC66A7C).
CGStorageOP          g_StorageOP;               // 0xC66A98 vftable 0xAEC6EC
CGPCInventoryOP      g_PCInventoryOP;           // 0xC66AA0 vftable 0xAEC7A4
CGNPCInventoryOP     g_NPCInventoryOP;          // 0xC66AAC vftable 0xAEC85C
CGCOSInventoryOP     g_COSInventoryOP;          // 0xC66AB8 vftable 0xAEC914
CGAvatarInventoryOP  g_AvatarInventoryOP;       // 0xC66AC4 vftable 0xAEC9CC
CGChestOP            g_ChestOP;                 // 0xC66AD0 vftable 0xAECA84
CGGuildChestOP       g_GuildChestOP;            // 0xC66ADC vftable 0xAECB3C
CGMagicCubeStorageOP g_MagicCubeStorageOP;      // 0xC66AE8 vftable 0xAECBF4

CGStorageOP* CGStorageOP::GetByType(int nType)
{
    switch (nType)
    {
    case -1:
        return (CGStorageOP*)&g_StorageOP;
    case 0:
        return (CGStorageOP*)&g_PCInventoryOP;
    case 1:
        return (CGStorageOP*)&g_NPCInventoryOP;
    case 2:
        return (CGStorageOP*)&g_COSInventoryOP;
    case 3:
        return (CGStorageOP*)&g_ChestOP;
    case 4:
        return (CGStorageOP*)&g_GuildChestOP;
    case 5:
        return (CGStorageOP*)&g_AvatarInventoryOP;
    case 6:
        return (CGStorageOP*)&g_MagicCubeStorageOP;
    default:
        BSAssertFail();
        return NULL;
    }
}

BOOL CGObjChar::IsSelfOrOwnCOS(CGObjChar* pObj)
{
    if (this == pObj)
        return TRUE;
    if (IsPC() && pObj->IsCOS())
        return static_cast<CGObjCOS*>(pObj)->GetOwner() == this;
    if (IsCOS() && pObj->IsPC() && static_cast<CGObjCOS*>(this)->GetOwner() == pObj)
        return TRUE;
    return FALSE;
}

// ---------------------------------------------------------------------------------------------
// The interactions, the item drop, the teleport check and the share of a kill

void CGObjChar::WriteAvailableInteractions(DWORD_PTR dwArg1, CMsg* pMsg)
{
    CGObjChar* pPC = (CGObjChar*)dwArg1;
    // The interactions of the object for this player: CGObj's set copied.
    m_setInteractionPerGObj.clear();
    for (std::set<BYTE>::iterator it = m_setInteraction.begin(); it != m_setInteraction.end();
         ++it)
    {
        if (m_setInteractionPerGObj.find(*it) == m_setInteractionPerGObj.end())
            m_setInteractionPerGObj.insert(*it);
    }
    if (pPC->IsPC() && IsNPCNPC())
    {
        CGObjNPC::PrepareTalk(this, pPC);                                 // sub_4C93D0
        static_cast<CGObjPC*>(pPC)->m_bTalking = 1;                     // +0x1CA0
        if (IsFirstTalkMenuEnable())
        {
            // The talk menu items of the NPC (+0x1D24, 12-byte entries).
            std::vector<GOBJ_TALK_MENU_ITEM>& vecMenu = static_cast<CGObjNPCNPC*>(this)->m_vecTalkMenu;
            DWORD dwCount = (DWORD)vecMenu.size();
            // sub_4F0420
            static_cast<CGObjPC*>(pPC)->ShowTalkMenu(dwCount, &vecMenu.at(0));
        }
        RaiseEvent2(11, 0, pPC);
        static_cast<CGObjNPCNPC*>(this)->OnTalkStart(pPC);    // slot 400
    }
    WriteVitalInfo(1, pMsg);
    BYTE byCount = (BYTE)m_setInteractionPerGObj.size();
    pMsg->WriteBytes(&byCount, 1);
    for (std::set<BYTE>::iterator it = m_setInteractionPerGObj.begin();
         it != m_setInteractionPerGObj.end(); ++it)
    {
        pMsg->WriteBytes(&*it, 1);
    }
    WORD wValue = 0;
    if (CGObjNPC::Sub4C95C0(this, &wValue))
        pMsg->WriteBytes(&wValue, 2);
    if (IsNPCNPC())
    {
        if (!g_pFlagWorldManager)
            BSAssertFail();
        BYTE byFlag = g_pFlagWorldManager->GetKisaengFlag(this, pPC);
        pMsg->WriteBytes(&byFlag, 1);
    }
    if (IsNPCNPC() && strstr(GetCodeName(), "NPC_BATTLE_ARENA_MANAGER"))
    {
        if (!g_pBattleArenaManager)
            BSAssertFail();
        DWORD dwValue = g_pBattleArenaManager->GetNPCFlags(pPC, this);
        pMsg->WriteBytes(&dwValue, 2);
    }
}

int CGObjChar::ForceDropItem(DWORD_PTR dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD_PTR dwArg4,
                             DWORD dwArg5, DWORD dwArg6, DWORD dwArg7, DWORD_PTR dwArg8)
{
    const char* pszCodeName = (const char*)dwArg1;
    int nCount = (int)dwArg2;
    DWORD dwOwnerID = dwArg3;
    BYTE* pbyOptLevel = (BYTE*)dwArg4;
    BOOL bLargeStack = (BOOL)dwArg5;
    BOOL bNoOwner = (BOOL)dwArg6;
    int nData = (int)dwArg7;
    void* pBindingOptions = (void*)dwArg8;

    const RefObjCommon* pRef;
    {
        std::string strCodeName(pszCodeName, strlen(pszCodeName));
        if (!g_pGameReferenceData)
            BSAssertFail();
        pRef = (const RefObjCommon*)g_pGameReferenceData->FindObjByCodeName(strCodeName);
    }
    if (!pRef)
        return 0;
    if (pbyOptLevel && *pbyOptLevel >= 8)
        *pbyOptLevel = 8;

    if (!g_pShardDB)
        BSAssertFail();
    CInstanceItem* pRecord = (CInstanceItem*)g_pShardDB->GetTable(4)->CreateRecord();
    pRecord->InitData();
    const CDBTableInfo& info = CInstanceItem::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->RefItemID, pRef->ID, 0);
    DBRecord_SetColumn(pRecord, info, pRecord->OptLevel, pbyOptLevel ? *pbyOptLevel : 0, 3);
    DBRecord_SetColumn(pRecord, info, pRecord->Variance, 0, 4);
    DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum, 0, 5);
    WORD wTypeID = pRef->GetTypeID();
    if (!(wTypeID & 2) && (wTypeID & 0x1C) == 0x0C)
    {
        if ((wTypeID & 0x60) == 0x20)
        {
            // An equipment: the durability of the reference.
            DBRecord_SetColumn(pRecord, info, pRecord->Data,
                               (int)((const RefObjItem*)pRef)->Dur.L, 2);
            DBRecord_SetColumn(pRecord, info, pRecord->MagParamNum, 0, 5);
        }
        else if ((wTypeID & 0x60) == 0x60)
        {
            // An expendable: the count, 1 .. 10000 (1 .. 20000 with the flag).
            int nMax = bLargeStack ? 20000 : 10000;
            if (nCount < 1)
                nCount = 1;
            else if (nCount >= nMax)
                nCount = nMax;
            DBRecord_SetColumn(pRecord, info, pRecord->Data, nCount, 2);   // sub_42FC10
        }
        else if ((wTypeID & 0x60) == 0x40)
        {
            DBRecord_SetColumn(pRecord, info, pRecord->Data, nData, 2);
        }
    }

    CGItem* pItem = NULL;
    if (!pBindingOptions ||
        ((CInstanceItem*)pRecord)->CreateRentInfo(g_pShardDB->GetTable(0x34), (const RefRentItem*)pBindingOptions))
    {
        if (!g_pGObjFactory)
            BSAssertFail();
        GOBJ_POSITION pos;
        pItem = g_pGObjFactory->CreateItem(pRecord, *(DWORD*)GetWorldID(&pos), 0, 0,
                                       1);
    }
    if (!pItem)
    {
        // The record goes back to its table.
        if (!g_pShardDB)
            BSAssertFail();
        g_pShardDB->GetTable(4)->FreeRecord(pRecord);       // sub_972210
        return 0;
    }

    DWORD dwPickOwner = 0;
    CGObjChar* pOwner = CGame::FindObjectByID(dwOwnerID);
    if (pOwner && pOwner->IsPC() && !bNoOwner)
    {
        dwPickOwner = pOwner->GetJID();
        if (GObj_Cast(pItem)->IsQuest_n_EventItem())
            pItem->SetCreaterName(pOwner->GetCharName());
    }
    else if (bNoOwner && GObj_Cast(pItem)->IsQuest_n_EventItem())
    {
        pItem->SetCreaterName(GetCharName());
    }
    pItem->SetPickOwner(dwPickOwner);                             // sub_4901B0
    const GOBJ_PLACE& place = GetPlace();
    if (!pItem->DropToGround(*(DWORD*)&m_WorldContext.m_wWorldID, place.dw00, place.dw04,
                      place.wRegionID, place.x, place.y, place.z, 5))
    {
        GetSingleton_CGame()->RemoveObject(GObj_Cast(pItem));
        return 0;
    }
    return 1;
}

int CGObjChar::UseTeleport(const DWORD* pTarget, int nFlag)
{
    if (m_EventHandlers.IsEventBlocked(1, 25) != 1)
    {
        CGameEventArg arg;
        arg.WritePtr(this);
        arg.WritePtr(pTarget);
        arg.WriteDWORD((DWORD)nFlag);
        if (m_EventHandlers.Fire(1, 25, &arg) == 3)
            return 1;
    }
    GOBJ_POSITION pos;
    GetWorldID(&pos);
    if (!g_pGame)
        BSAssertFail();
    CGObj* pObj = CGame::FindListBObject((const DWORD*)&pos, pTarget[0]);
    // Slot 307 of an event zone: its state (1 closed, 2 open).
    if (pObj && pObj->IsEventZone() == 1 && ((CGObjEventZone*)pObj)->GetZoneState() == 1)
    {
        StopMove(GetMoveAngle(), 1);
        return 1;
    }
    // The kind of the target (+0x3C).
    int nKind = (int)pTarget[15];
    if (nKind == 1)
    {
        if (nFlag != 1)
            return 0;
    }
    else if (nKind == 2)
    {
        if (!g_pSiegeFortressMgr)
            BSAssertFail();
        if (g_pSiegeFortressMgr->HasStruct(pTarget[0]) != 1 || nFlag != 1)
            return 0;
    }
    else if (nKind == 3)
    {
        if (!g_pSiegeFortressMgr)
            BSAssertFail();
        if (g_pSiegeFortressMgr->HasActiveStruct(pTarget[0]) || nFlag != 1)
            return 0;
    }
    else
    {
        return 0;
    }
    StopMove(GetMoveAngle(), 1);
    return 1;
}

void CGObjChar::RaisePartyEvent(CGObjChar* pTarget, BYTE byKind)
{
    GOBJ_PARTY_INFO* pInfo = new GOBJ_PARTY_INFO;
    if (pTarget->GetPartyInfo((DWORD_PTR)pInfo) && (pInfo->byFlags & 1) && (pInfo->byFlags & 2))
    {
        // A shared party: the share of slot 325.
        SharePartyEvent(pTarget, byKind);
    }
    else if (byKind == 4 || byKind == 53)
    {
        pTarget->RaiseEvent2(byKind, 0, this);
    }
    else if (byKind == 6)
    {
        RaiseEvent2(6, 0, pTarget);
    }
    delete pInfo;
}

// The share of an event (kill 4 / 53, pick 6) between the members of a shared party: slot 425
// of the target fills the share for each event ID, slot 326 hands the event out. IDs above
// 10000 are not shared (slot 326 without a share: every member in range).
void CGObjChar::SharePartyEvent(CGObjChar* pTarget, BYTE byKind)
{
    GOBJ_PARTY_SHARE* pShare = new GOBJ_PARTY_SHARE;            // sub_4A65D0
    if (byKind == 53)
    {
        std::vector<DWORD> vecID;                               // sub_4A7A30
        if (GetSingleton_CQuestManager()->GetKind53EventIDs(&vecID))
        {
            std::vector<DWORD>::iterator itEnd = vecID.end();
            for (std::vector<DWORD>::iterator it = vecID.begin(); it != itEnd; ++it)
            {
                if (*it <= 10000 && static_cast<CGObjPC*>(pTarget)->vf425(pShare, *it))
                    DistributePartyEvent(pShare, pTarget, 53, *it);
            }
        }
        // sub_4A7A80 destroys vecID.
        delete pShare;                                          // sub_4A7BB0
        return;
    }

    std::vector<DWORD>::iterator itEnd = g_vecGlobalEventID.end();
    for (std::vector<DWORD>::iterator it = g_vecGlobalEventID.begin(); it != itEnd; ++it)
    {
        if (*it > 10000)
            DistributePartyEvent(NULL, pTarget, byKind, *it);
        else if (static_cast<CGObjPC*>(pTarget)->vf425(pShare, *it))
            DistributePartyEvent(pShare, pTarget, byKind, *it);
    }

    std::vector<DWORD> vecID;
    if (GetSingleton_CQuestManager()->GetObjEventIDs(this, &vecID))
    {
        std::vector<DWORD>::iterator itIDEnd = vecID.end();
        for (std::vector<DWORD>::iterator it = vecID.begin(); it != itIDEnd; ++it)
        {
            if (*it > 10000)
            {
                // Not shared: the target alone (a kind other than 4 / 6 is dropped).
                if (byKind == 4)
                    pTarget->RaiseEvent2(4, *it, this);
                else if (byKind == 6)
                    RaiseEvent2(6, *it, pTarget);
            }
            else if (static_cast<CGObjPC*>(pTarget)->vf425(pShare, *it))
            {
                DistributePartyEvent(pShare, pTarget, byKind, *it);
            }
        }
        pShare->vecMemberJID.clear();
    }
    vecID.clear();
    // sub_4A7B40 destroys vecID.
    delete pShare;                                              // sub_4A7BB0
}

void CGObjChar::DistributePartyEvent(GOBJ_PARTY_SHARE* pShare, CGObjChar* pTarget, BYTE byKind, int nArg4)
{
    DWORD dwEventID = (DWORD)nArg4;
    if (!pShare)
    {
        // Every member of the party of the target in range.
        GOBJ_PARTY_INFO info;                                   // sub_4A7630
        if (!pTarget->GetPartyInfo((DWORD_PTR)&info))
            BSAssertFail();
        std::vector<DWORD>::iterator itEnd = info.vecMemberJID.end();
        for (std::vector<DWORD>::iterator it = info.vecMemberJID.begin(); it != itEnd; ++it)
        {
            CGObjChar* pMember = (CGObjChar*)GObj_Cast(CGame::FindPCByJID(*it));
            if (!pMember || !IsInShareRange(pTarget, pMember))
                continue;
            if (byKind == 4 || byKind == 53)
                pMember->RaiseEvent2(byKind, dwEventID, this);
            else if (byKind == 6)
                RaiseEvent2(6, dwEventID, pMember);
        }
        return;                                                 // sub_4A7680 destroys info
    }

    switch (pShare->byKind)
    {
    case 0:
    {
        // The members in turn from byNext.
        BYTE byCount = (BYTE)pShare->vecMemberJID.size();
        if (byCount <= pShare->byNext)
            pShare->byNext = 0;
        if (byKind == 4 || byKind == 53)
        {
            for (int i = 0; i < (int)byCount; ++i)
            {
                // BUG(GS-491): byNext only moves on for a member found on this server; a member
                // whose turn it is and who is not here keeps the turn, so nobody gets the event.
                CGObjChar* pMember =
                    (CGObjChar*)GObj_Cast(CGame::FindPCByJID(pShare->vecMemberJID.at(pShare->byNext)));
                if (!pMember)
                    continue;
                if (IsInShareRange(pTarget, pMember))
                {
                    pMember->RaiseEvent2(byKind, dwEventID, this);
                    BYTE byResult = pMember->GetEventResultInfo(dwEventID, byKind);
                    if (byResult == 1)
                    {
                        // Taken: the next member gets the next turn.
                        pShare->byNext = NextShareIndex(pShare->byNext, byCount);
                        static_cast<CGObjPC*>(pMember)->vf424(dwEventID, pShare->byNext,
                                                              pShare->dw02);
                        return;
                    }
                    if (byResult != 2)
                        continue;
                }
                // Out of range (or result 2): the turn passes on.
                pShare->byNext = NextShareIndex(pShare->byNext, byCount);
                static_cast<CGObjPC*>(pMember)->vf424(dwEventID, pShare->byNext, pShare->dw02);
            }
        }
        else if (byKind == 6)
        {
            CGObjChar* pMember =
                (CGObjChar*)GObj_Cast(CGame::FindPCByJID(pShare->vecMemberJID.at(pShare->byNext)));
            if (pMember)
            {
                RaiseEvent2(6, dwEventID, pMember);
                BYTE byResult = pMember->GetEventResultInfo(dwEventID, 6);
                if (byResult == 1 || byResult == 2)
                    pShare->byNext =
                        NextShareIndex(pShare->byNext, (BYTE)pShare->vecMemberJID.size());
                static_cast<CGObjPC*>(pMember)->vf424(dwEventID, pShare->byNext, pShare->dw02);
            }
        }
        break;
    }
    case 1:
    case 4:
    case 5:
    {
        // Every member of the share in range.
        std::vector<DWORD>::iterator itEnd = pShare->vecMemberJID.end();
        for (std::vector<DWORD>::iterator it = pShare->vecMemberJID.begin(); it != itEnd; ++it)
        {
            CGObjChar* pMember = (CGObjChar*)GObj_Cast(CGame::FindPCByJID(*it));
            if (!pMember || !IsInShareRange(pTarget, pMember))
                continue;
            if (byKind == 4 || byKind == 53)
                pMember->RaiseEvent2(byKind, dwEventID, this);
            else if (byKind == 6)
                RaiseEvent2(6, dwEventID, pMember);
        }
        break;
    }
    case 2:
    case 3:
        // The target alone.
        if (byKind == 4 || byKind == 53)
            pTarget->RaiseEvent2(byKind, dwEventID, this);
        else if (byKind == 6)
            RaiseEvent2(6, dwEventID, pTarget);
        break;
    default:
        BSAssertFail();
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// The equipment rolls of the skill part

void CGObjChar::RollStorageState(const int* pnArgs)
{
    if (!IsPC())
        return;
    BYTE bySlot;
    if (pnArgs[0] == 1)
        bySlot = 6;
    else if (pnArgs[0] == 2)
        bySlot = 7;
    else
        return;
    CGItem* pItem = m_Inventory.GetItem(bySlot);
    if (!pItem)
        return;
    // The durability (Data) of the item's record.
    const CInstanceItem* pRecord = (const CInstanceItem*)GObj_Cast(pItem)->m_pRecord;
    if (pRecord->Data <= 0 || bySlot == 0xFF)
        return;
    if (m_SkillBlock.Roll(pnArgs[1], 0x4A000000))
        OffsetItemDurability(bySlot, 0xFFFFFFFF);
}

void CGObjChar::RollBeserkState(BYTE byKind, int nLevel)
{
    if (!IsPC())
        return;
    int nChance = 2 * (BYTE)nLevel;
    if (nChance < 0)
        nChance = 0;
    else if (nChance >= 100)
        nChance = 100;
    BYTE bySlot;
    switch (byKind)
    {
    case 0:
        if (abs(rand()) % 100 + 1 > nChance)
            return;
        bySlot = 6;
        break;
    case 1:
        {
            int i;
            for (i = 0; i <= 7; ++i)
            {
                if (i != 6 && abs(rand()) % 100 + 1 <= nChance)
                    break;
            }
            if (i > 7)
                return;
            bySlot = (BYTE)i;
            if (bySlot == 0xFF || bySlot == 8)
                return;
        }
        break;
    case 2:
        if (abs(rand()) % 100 + 1 > nChance)
            return;
        bySlot = 7;
        break;
    default:
        return;
    }
    OffsetItemDurability(bySlot, 0xFFFFFFFF);
}

BOOL TypeID_MatchFilter(DWORD dwTypeID, DWORD dwFilter)
{
    DWORD dwTID1 = (BYTE)dwFilter >> 2 & 7;
    if (dwTID1 && ((BYTE)dwTypeID >> 2 & 7) != dwTID1)
        return FALSE;
    DWORD dwTID2 = (BYTE)dwFilter >> 5 & 3;
    if (dwTID2 && ((BYTE)dwTypeID >> 5 & 3) != dwTID2)
        return FALSE;
    DWORD dwTID3 = dwFilter >> 7 & 0xF;
    if (dwTID3 && (dwTypeID >> 7 & 0xF) != dwTID3)
        return FALSE;
    DWORD dwTID4 = (WORD)dwFilter >> 11;
    if (dwTID4 && (WORD)dwTypeID >> 11 != dwTID4)
        return FALSE;
    return TRUE;
}

WORD CGObjChar::FindTarget(DWORD dwTargetID, CGObjChar** ppTarget, DWORD dwTypeFilter)
{
    *ppTarget = CGame::FindObjectByID(dwTargetID);
    if (!*ppTarget)
        return 0;
    if (IsPC() && (*ppTarget)->IsPC())
    {
        // A player that may not be attacked (sub_59E130) must be in the same party.
        CGObjChar* pTarget = *ppTarget;
        if (!pTarget->m_SkillBlock.IsIncompatibleWith(this))
        {
            if (!static_cast<CGObjPC*>(pTarget)->GetParty())
                return 0;
            DWORD dwTargetParty = static_cast<CGObjPC*>(pTarget)->GetPartyID();
            if (static_cast<CGObjPC*>(this)->GetPartyID() != dwTargetParty)
                return 0;
        }
    }
    if ((WORD)dwTypeFilter)
    {
        WORD wTypeID;
        if (!TypeID_MatchFilter(*(*ppTarget)->GetTID(&wTypeID), dwTypeFilter))
            return 3;
    }
    CGObjChar* pTarget = *ppTarget;
    WORD wTargetRegion;
    WORD wCharRegion;
    const WORD* pwTargetRegion = pTarget->GetRegionID(&wTargetRegion);
    const WORD* pwCharRegion = GetRegionID(&wCharRegion);
    if (!RegionID::IsNear(pwCharRegion, pwTargetRegion))
        return 3;

    // The range by the kind of the target.
    float fRange = 320.0f;
    if (pTarget->IsPC() == 1)
        fRange = 600.0f;
    else if ((*ppTarget)->IsNPCNPC() == 1)
        fRange = 300.0f;
    else if ((*ppTarget)->IsMonster() == 1)
        fRange = 500.0f;
    else if ((*ppTarget)->IsCOS() == 1)
        fRange = 1500.0f;
    else if ((*ppTarget)->IsStruct() == 1)
        fRange = 800.0f;
    else if ((*ppTarget)->IsItem() == 1)
        fRange = 10.0f;
    else if ((*ppTarget)->IsPet() == 1)
        fRange = 500.0f;

    const GOBJ_PLACE& placeTarget = (*ppTarget)->GetPlace();
    const GOBJ_PLACE& placeChar = GetPlace();
    Vector3 vTo = { placeTarget.x, placeTarget.y, placeTarget.z };
    Vector3 vFrom = { placeChar.x, placeChar.y, placeChar.z };
    const WORD* pwToRegion = (*ppTarget)->GetRegionID(&wTargetRegion);
    const WORD* pwFromRegion = GetRegionID(&wCharRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pwFromRegion, pwToRegion);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x + vOffset.z * vOffset.z;
    if (fRange < (float)sqrt(fSquare))                          // __CIsqrt_wrap
        return 4;
    return 1;
}

BOOL CGObjChar::CanPickItem(DWORD dwItemID, WORD* pwResult, float fRange, CGObj** ppItem)
{
    *pwResult = 3;
    *ppItem = CGame::FindObjectByID(dwItemID);
    if (!*ppItem || !(*ppItem)->IsItem())
        return FALSE;
    if (!(*ppItem)->CanPick())
    {
        *pwResult = 0x1839;
        return FALSE;
    }
    if ((*ppItem)->IsQuest_n_EventItem())
    {
        // A quest item: slot 81 event 15 decides for the player (a pet: its owner).
        if (IsPet() == 1)
        {
            CGObjChar* pOwner = static_cast<CGObjCOS*>(this)->GetOwner();
            if (!pOwner)
                return FALSE;
            pOwner->RaiseEvent2(15, 0, *ppItem);
            if (!static_cast<CGObjCOS*>(this)->GetOwner()->m_dwEventResult)
            {
                *pwResult = 0x1874;
                return FALSE;
            }
        }
        else
        {
            RaiseEvent2(15, 0, *ppItem);
            if (!m_dwEventResult)
            {
                *pwResult = 0x1874;
                return FALSE;
            }
        }
    }
    if (*ppItem == (CGObj*)this)
        return *pwResult == 1;

    const GOBJ_PLACE& placeItem = (*ppItem)->GetPlace();
    const GOBJ_PLACE& placeChar = GetPlace();
    Vector3 vTo = { placeItem.x, placeItem.y, placeItem.z };
    Vector3 vFrom = { placeChar.x, placeChar.y, placeChar.z };
    WORD wItemRegion;
    WORD wCharRegion;
    const WORD* pwToRegion = (*ppItem)->GetRegionID(&wItemRegion);
    const WORD* pwFromRegion = GetRegionID(&wCharRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pwFromRegion, pwToRegion);
    if (fRange < vOffset.Length())
    {
        *pwResult = 4;
        return *pwResult == 1;
    }
    if ((*ppItem)->GetLifeState() != 2)
    {
        *pwResult = 3;
        return *pwResult == 1;
    }
    CGItem* pItem = (CGItem*)*ppItem;
    if (pItem->m_pOwner)
    {
        *pwResult = 0x1813;
        return *pwResult == 1;
    }
    // The JID of the player the item is kept for (0: anybody, -1: nobody).
    DWORD dwPickOwner = pItem->m_dwPickOwnerJID;
    if (dwPickOwner == 0xFFFFFFFF)
    {
        *pwResult = 3;
        return FALSE;
    }

    CGObjChar* pPicker;
    CGObjChar* pPickOwner;
    if (IsPet() == 1)
    {
        // A pet: the item must be reachable; the owner of the pet picks.
        GOBJ_PLACE placeTo = (*ppItem)->GetPlace();                   // sub_4115D0
        GOBJ_PLACE* pCur = &GetPlace();
        DWORD dwMove;
        if (IsPC() || IsCOS())
            dwMove = g_pRegionManager->ResolveMove(1, 1, pCur, &placeTo, 0, NULL);
        else
            dwMove = g_pRegionManager->ResolveMove(0, 1, pCur, &placeTo, 0, NULL);
        if (dwMove & 1)
        {
            *pwResult = 0x1899;
            return FALSE;
        }
        pPicker = static_cast<CGObjCOS*>(this)->GetOwner();
        if (!pPicker)
            return FALSE;
        DWORD dwJID = pPicker->GetJID();
        if (!dwPickOwner || dwPickOwner == dwJID)
        {
            *pwResult = 1;
            return TRUE;
        }
        pPickOwner = (CGObjChar*)GObj_Cast(CGame::FindPCByJID(dwPickOwner));
        if (!pPickOwner)
        {
            // The keeper is not on this server: anybody may pick (result 1, FALSE returned; the
            // callers read the result).
            *pwResult = 1;
            return FALSE;
        }
    }
    else
    {
        DWORD dwJID = GetJID();
        if (!dwPickOwner || dwPickOwner == dwJID)
        {
            *pwResult = 1;
            return TRUE;
        }
        pPickOwner = (CGObjChar*)GObj_Cast(CGame::FindPCByJID(dwPickOwner));
        if (!pPickOwner)
        {
            *pwResult = 1;
            return FALSE;
        }
        if (!IsPC())
        {
            *pwResult = 0x1812;
            return FALSE;
        }
        pPicker = this;
    }

    // Another player's item: any item but TypeID 3-3-9 (only ITEM_QNO_RM_ARCHEMY of those) goes
    // to a member of the keeper's party when the party shares the items.
    WORD wTypeID;
    if (InstanceItem_IsTypeID(*(*ppItem)->GetTID(&wTypeID), 3, 9) == 1 &&
        CompareStringA(0x400, 0, (*ppItem)->GetCodeName(), 19, "ITEM_QNO_RM_ARCHEMY", 19) !=
            CSTR_EQUAL)
    {
        *pwResult = 0x1812;
        return FALSE;
    }
    if (!static_cast<CGObjPC*>(pPicker)->GetParty() || !static_cast<CGObjPC*>(pPickOwner)->GetParty())
    {
        *pwResult = 0x1812;
        return FALSE;
    }
    DWORD dwOwnerParty = static_cast<CGObjPC*>(pPickOwner)->GetPartyID();
    // BUILD: the condition was lost in restructure R4a (375c825); restored from a228d6d.
    if (static_cast<CGObjPC*>(pPicker)->GetPartyID() != dwOwnerParty ||
        !(static_cast<CGObjPC*>(pPicker)->GetPartyFlags() & 2))
    {
        *pwResult = 0x1812;
        return FALSE;
    }
    *pwResult = 1;
    return TRUE;
}

PFN_CHAR_MSG_HANDLER g_apfnCharMsgHandler[0x800];

// The index of the last message slot 376 dispatched (word_D6DE14).
WORD g_wLastCharMsgIndex;

C_ASSERT(sizeof(PFN_CHAR_MSG_HANDLER) == 8);

// ---------------------------------------------------------------------------------------------
// The scheduler callbacks (vcall thunks of the slots, registered by the constructor)

// sub_4AC6B0
void CGObjChar::OnSchedule1s()
{
    OnTick1s();
}

// sub_4AC6C0
void CGObjChar::OnSchedule30s()
{
    OnTick30s();
}

// sub_4AC6D0
void CGObjChar::OnSchedule10s()
{
    OnTick10s();
}

// sub_4AC6F0
void CGObjChar::OnSchedule4s()
{
    RegenerateHPMP();
}

// sub_4AC700
void CGObjChar::OnSchedule60s()
{
    OnTick60s();
}

// sub_4AC710
void CGObjChar::OnSchedule600s()
{
    OnTick600s();
}

// ---------------------------------------------------------------------------------------------
// sub_4AC7D0 (CGObjChar::vf198): the bonuses of a hwan level (m_vecHWANLevel); a level beyond it
// asserts and gives NULL.

const std::vector<GOBJ_HWAN_BONUS>* CReferenceData::GetHwanBonus(BYTE byLevel)
{
    const std::vector<const std::vector<GOBJ_HWAN_BONUS>*>& vec =
        reinterpret_cast<const std::vector<const std::vector<GOBJ_HWAN_BONUS>*>&>(m_vecHWANLevel);
    if (byLevel >= vec.size())
    {
        BSAssertFail();
        return NULL;
    }
    return vec[byLevel];
}

// ---------------------------------------------------------------------------------------------
// Former inline wrappers (R4b3), defined here because their headers cannot see the class

// (moved from AsyncQuery_Storage.h: the class is incomplete there)
// slot 1 (+0x04): the reference object ID.
DWORD CGObjChar::GetRefID()
{
    return GObj_Cast(this)->GetRefObjID();
}

// (moved from GCharAbnormalStatusMgr.h: the class is incomplete there)
// +0x2038 of a player (tested 0 before the PvP check): the size of CGObjPC::m_map2030.
// +0xA0C of a character: set to the refresh flag when the states change.
BYTE& CGObjChar::SendAbnormalFlag()
{
    return this->m_bySendAbnormal;
}

// (moved from GItemEquip.h: the class is incomplete there)
// sub_4AB370 (character in edx, value in eax, argument in ecx; GS25's CGObjChar part):
// CGStorage::ApplySetItemOptLevel2ThisGroup (sub_4B90D0, operation slot 42) of the inventory
// (+0x1C10) with (pArg, nValue): ecx is pushed last, so it is the first argument.
void CGObjChar::ApplySetItemOptLevel2ThisGroup(INT_PTR nValue, void* pArg)
{
    (&m_Inventory)->ApplySetItemOptLevel2ThisGroup((DWORD_PTR)pArg,
                                            (DWORD)nValue);
}

// (moved from GObjExtern.h: the class is incomplete there)
// slot 10 (+0x28)
int CGObjChar::IsMob()
{
    return GObj_Cast(this)->IsMonster();
}

// (moved from GObjExtern.h: the class is incomplete there)
// slot 66 (+0x108)
int CGObjChar::GetHP()
{
    return GObj_Cast(this)->GetCurHP();
}

// (moved from GObjExtern.h: the class is incomplete there)
// slot 75 (+0x12C), 3: unique
BYTE CGObjChar::GetMobRarity()
{
    return GObj_Cast(this)->GetMonsterClass();
}

// (moved from GObjPC_2.h: the class is incomplete there)
// The skill block (CGObjChar +0xA30) +0x1E8: the object that forces the target of a character
// (+0x18 -> +0x28: the game ID of the target), NULL without one.
// (moved from GObjRelationMgr.h: the class is incomplete there)
// +0x88: the position of the object (GOBJ_PLACE + 0x0C, GS4).
const Vector3* CGObjChar::GetPlacePos()
{
    return (const Vector3*)&GObj_Cast(this)->m_WorldContext.m_Place.x;
}

// (moved from GSkillObject.h: the class is incomplete there)
// The skill block of a character (+0xA30, the active skills and buffs).
BYTE* CGObjChar::GetSkillBlock()
{
    return (BYTE*)&m_SkillBlock;
}

// (moved from GameServerExtern.h: the class is incomplete there)
// slot 5
const GOBJ_POSITION* CGObjChar::GetPosition(GOBJ_POSITION* pBuffer)
{
    return GObj_Cast(this)->GetWorldID(pBuffer);
}

// (moved from Transaction.h: the class is incomplete there)
// The object ID of a character (+0x08).
DWORD CGObjChar::GetObjectID()
{
    return m_dwGameID;
}

// (moved from Transaction.h: the class is incomplete there)
// The lock count of a player (+0x1CE4; the counted Unlock of the guild / training camp jobs)
// and its training camp (+0x1CCC): CGObjPC::m_nLockCount / m_pTrainingCamp (GObjPC.h).
// The block +0xA30 of a character (the active skills / buffs).
BYTE* CGObjChar::GetBlockA30()
{
    return (BYTE*)&m_SkillBlock;
}

// (moved from Transaction.h: the class is incomplete there)
// The murder state of a character: the state block (+0x30), BYTE +0x0C.
BYTE CGObjChar::GetMurderState()
{
    return *(m_pLifeState + 0x0C);
}
