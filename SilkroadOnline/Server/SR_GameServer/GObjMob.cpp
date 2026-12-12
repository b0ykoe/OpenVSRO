#include "SR_GameServer/GObjMob.h"
#include "SR_GameServer/GEventDaemon.h"        // CGEventDaemon::KillByName
#include "SR_GameServer/EventDaemon_Action.h"  // CEDA_ObjSpawner
#include "SR_GameServer/EDA_ShowMsg.h"         // EDA_SpawnGObj

#include <math.h>
#include <stdlib.h>

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "BSNet/NetEngineLog.h"
#include "Common/Framework/MassiveMsg.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/FleaMarket.h"          // CGObj::SendToRegion
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GameExtern.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GItemExpendable.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/GPackageItem.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataDrop.h"          // CRefDropData::GenerateMonsterDrops
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"        // CReferenceData::m_MagicOpt
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/TableKeeper.h"

#include "SR_GameServer/GObjNPC.h"
#include <string.h>
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/Region.h"                 // CRegion::m_pRef

// The source file the CLAMP line of slot 362 names.
static const char s_szGObjMobFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GObjMob.cpp";

// The events of kind 1 the ticks fire with the monster as the argument.
void CGObjMob::FireTickEvent(int nEvent)
{
    if (m_EventHandlers.IsEventBlocked(1, nEvent) == 1)
        return;
    CGameEventArg arg;
    arg.WritePtr(this);
    m_EventHandlers.Fire(1, nEvent, &arg);
}

INT_PTR CGObjNPC::vf333(DWORD_PTR dwArg1)
{
    GOBJNPC_INFO333* pOut = (GOBJNPC_INFO333*)dwArg1;
    pOut->f08 = 0.0f;
    pOut->pRefObj = NULL;
    pOut->f0C = 0.0f;
    pOut->by04 = 0;
    pOut->by05 = 0;
    for (int i = 0; i < 9; ++i)
        pOut->adw10[i] = 0;
    pOut->pRefObj = m_pRecord->m_pRefObj;
    return (INT_PTR)pOut;
}

// Record 0xADEB68: name 0xAEDD18, size 0x1D28, no factory, base CGObjNPC (0xADEB54).
BS_IMPLEMENT_RUNTIME_CLASS(CGObjMob, NULL, NULL, &CGObjNPC::classCGObjNPC)

CChunkAllocatorST<CGObjMob> CGObjMob::s_Pool(NULL, 0, 500, "CGObjMob");

// ---------------------------------------------------------------------------------------------
// The pool

// sub_4C0E70: a monster of the pool, reset and marked as alive.
CGObj* GObjPool_New1_2_1()
{
    return GObjPool_New(CGObjMob::s_Pool);
}

void CGObjMob::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGObjMob");
}

// ---------------------------------------------------------------------------------------------
// Construction, reset, initialisation

CGObjMob::CGObjMob()
{
    m_byRarity = 0;
}

CGObjMob::~CGObjMob()
{
}

void CGObjMob::Reset()
{
    CGObjNPC::Reset();
    m_fRarityScale = 1.0f;
    m_byRarity = 0;
    AddAvailableInteraction(5);
    m_dwLifeTime = 0xFFFFFFFF;
    int nRandom = rand() % 256;
    m_nQuestTimer = 0;
    m_bQuestTimer = 0;
    m_nWorldTimer = 0;
    m_bWorldTimer = 0;
    m_bySummonValue = 0;
    m_pLinkedMob = NULL;
    m_dw1D20 = 0;
    m_dwRandom = (DWORD)nRandom;
}

void CGObjMob::InitRarityScale()
{
    switch (m_byRarity & 0x0F)
    {
    case 1:
        m_fRarityScale = 1.5f;
        return;
    case 4:
        m_fRarityScale = 3.0f;
        return;
    case 6:
        m_fRarityScale = 1.7f;
        return;
    case 0:
    case 3:
    case 5:
    case 7:
    case 8:
        break;
    default:
        BSAssertFail();
        break;
    }
    m_fRarityScale = 1.0f;
}

BOOL CGObjMob::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                          DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    BOOL bResult = CGObjNPC::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5);
    if (!bResult)
        return bResult;

    m_byRarity = (BYTE)((const CharData*)dwArg5)->m_dwSummonerGameID;
    InitRarityScale();
    InitParams();
    PostInitialize();

    if (GetRefObjID() == g_dwAutoMobRefObjID)
        m_dwLifeTime = 60000;
    else if (IsThiefMonster())
        m_dwLifeTime = 20000;
    else
        m_dwLifeTime = (IsHunterMonster() != 1) ? 0xFFFFFFFF : 20000;

    const char* pszCode = GetCodeName();
    if (CompareStringA(0x400, 0x10001, pszCode, lstrlenA(pszCode), "MOB_QT_01_WINGTRIBE",
                       lstrlenA("MOB_QT_01_WINGTRIBE")) == CSTR_EQUAL)
    {
        m_nQuestTimer = 180000;
        m_bQuestTimer = 1;
    }
    pszCode = GetCodeName();
    if (CompareStringA(0x400, 0x10001, pszCode, lstrlenA(pszCode), "MOB_QT_02_PUNISHER_CLON",
                       lstrlenA("MOB_QT_02_PUNISHER_CLON")) == CSTR_EQUAL)
    {
        m_nQuestTimer = 300000;
        m_bQuestTimer = 1;
    }

    if (GetMonsterClass() == 7)
    {
        CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
        // The position is written into the place of the spawn argument (as the original).
        GOBJ_POSITION* pPos = GetWorldID((GOBJ_POSITION*)&dwArg5);
        if (!pMgr->Sub5F6C90(*(const DWORD*)pPos))
        {
            m_bWorldTimer = 1;
            m_nWorldTimer = 300000;
        }
    }
    return TRUE;
}

void CGObjMob::PostInitialize()
{
    CGObjNPC::PostInitialize();
    float fWalk = m_fRarityScale * m_fWalkSpeed;
    m_fWalkSpeed = fWalk;
    m_fRunSpeed = m_fRunSpeed * m_fRarityScale;
    m_Param.Set(0x17, 0, 0, fWalk);
    m_Param.Set(0x18, 0, 0, m_fRunSpeed);
}

void CGObjMob::LoadRefParams(DWORD dwArg1)
{
    CGObjNPC::LoadRefParams(dwArg1);
    float fHP = 100.0f;
    switch (GetMonsterType())
    {
    case 0:
        break;
    case 1:
        fHP = 1000.0f;
        break;
    default:
        BSAssertFail();
        break;
    }
    switch (GetMonsterClass())
    {
    case 0:
        break;
    case 1:
        fHP = fHP + fHP;
        break;
    case 4:
        fHP = (float)(fHP * 20.0);
        break;
    case 5:
        fHP = (float)(fHP * 100.0);
        break;
    case 6:
        fHP = (float)(fHP * 4.0);
        break;
    case 7:
        fHP = (float)(fHP * 30.0);
        break;
    case 3:
    case 8:
        return;
    default:
        BSAssertFail();
        return;
    }
    m_Param.Set(3, 3, 0, fHP);
}

int CGObjMob::CreateInventory(DWORD_PTR dwArg1)
{
    if (m_Inventory.m_pOwner && m_Inventory.m_nType != -1)
        BSAssertFail();
    const char* pszCode = GetCodeName();
    if (CompareStringA(0x400, 0x10001, pszCode, lstrlenA(pszCode), "MOB_AUTOMOB",
                       lstrlenA("MOB_AUTOMOB")) == CSTR_EQUAL)
    {
        return 1;
    }
    RefObjChar* pRef = (RefObjChar*)m_pRecord->m_pRefObj;
    if (pRef && pRef->InventorySize == 0xFF)
        return 1;

    // The original pushes the whole register of the rarity byte (the upper bytes are stale).
    BYTE byRarity = (BYTE)((const CharData*)dwArg1)->m_dwSummonerGameID;
    int nMinSize;
    switch (byRarity & 0x0F)
    {
    case 3:
    case 5:
    case 8:
        nMinSize = 60;
        break;
    case 4:
    case 7:
        nMinSize = 30;
        break;
    default:
        nMinSize = 9;
        break;
    }
    float fRatio = 1.0f;
    if (g_fDropItemRatio > 1.01f)
        fRatio = g_fDropItemRatio;

    CDBRecordList listItems;
    const RefObjChar* pRefObj = (const RefObjChar*)m_pRecord->m_pRefObj;
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(4);
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    CRefDropData::GenerateMonsterDrops(pRefObj,
                                       &reinterpret_cast<CReferenceData*>(pRefData)->m_MagicOpt,
                                       pTable, byRarity, &listItems, fRatio);
    if (listItems.size() > (unsigned int)nMinSize)
        nMinSize = (int)listItems.size();
    if (listItems.empty())
        return 1;
    if (!m_Inventory.Init(nMinSize, nMinSize, 1, this, &listItems, NULL, NULL, NULL))
    {
        CDBObjectList_DetachAndClear(&listItems, GetSingleton_CShardDB()->GetTable(4));
        return 0;
    }
    CDBObjectList_DetachAndClear(&listItems, GetSingleton_CShardDB()->GetTable(4));
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Rarity and monster slots

BYTE CGObjMob::GetMonsterClass()
{
    return m_byRarity & 0x0F;
}

BYTE CGObjMob::GetMonsterType()
{
    return m_byRarity >> 4;
}

int CGObjMob::IsPartySupportMonster()
{
    return (m_byRarity & 0xF0) == 0x10;
}

float CGObjMob::vf359()
{
    float f = 1.0f;
    switch (GetMonsterType())
    {
    case 0:
        break;
    case 1:
        f = 7.5f;
        break;
    default:
        BSAssertFail();
        break;
    }
    switch (GetMonsterClass())
    {
    case 0:
    case 3:
    case 8:
        return f;
    case 1:
        f = f + f;
        return f;
    case 4:
        f = (float)(f * 15.0);
        return f;
    case 5:
        f = (float)(f * 60.0);
        return f;
    case 6:
        f = (float)(f * 4.0);
        return f;
    case 7:
        f = (float)(f * 30.0);
        return f;
    default:
        return 1.0f;
    }
}

WORD CGObjMob::GetBCRadius()
{
    CInstanceObj* pRecord = m_pRecord;
    if (!pRecord->m_pRefObj)
        BSAssertFail();
    return (WORD)(int)((float)(int)pRecord->m_pRefObj->BCRadius * m_fRarityScale);
}

BOOL CGObjMob::ActivateAI(DWORD dwArg1)
{
    if (!m_pCmdSource)
        return 0;                       // the original returns what eax holds
    return m_pCmdSource->OnEvent(dwArg1 ? 30 : 31, 0, 0);
}

void CGObjMob::SetRegion(void* pRegion)
{
    m_pRegion = static_cast<CRegion*>(pRegion);
    if (m_pRegion && m_pRegion->m_pRef->IsBattleField)
        return;
    SetLifeState(3, 0xFF, 0.0f);
}

BOOL CGObjMob::ChangeRegionLink(void* pLink, DWORD dwArg2, BYTE byReason)
{
    if (pLink && m_pCmdSource)
        m_pCmdSource->OnEvent(13, (DWORD_PTR)pLink, 0);
    return CGObjNPC::ChangeRegionLink(pLink, dwArg2, byReason);
}

void CGObjMob::OnDamageDealt(DWORD_PTR dwArg1, DWORD dwArg2, DWORD_PTR dwArg3)
{
    if (IsThiefMonster() || IsHunterMonster())
        m_dwLifeTime = 20000;
}

// ---------------------------------------------------------------------------------------------
// Update, regeneration, the ticks

void CGObjMob::Update(float fElapsed)
{
    CGObjNPC::Update(fElapsed);
    if (m_dwLifeTime != 0xFFFFFFFF && GetLifeState() == 1)
    {
        DWORD dwElapsed = (DWORD)(int)(fElapsed * 1000.0);
        if (m_dwLifeTime > dwElapsed)
        {
            m_dwLifeTime -= dwElapsed;
        }
        else
        {
            SetLifeState(3, 0xFF, 0.0f);
            m_dwLifeTime = 0;
        }
    }
    if (m_bQuestTimer)
    {
        // The flag stays set: every later update sets the life state again.
        m_nQuestTimer = (int)((double)m_nQuestTimer - fElapsed * 1000.0);
        if (m_nQuestTimer <= 0)
            SetLifeState(3, 0xFF, 0.0f);
    }
    GetSingleton_CMainProcess();        // asserted, not used
    if (m_bWorldTimer)
    {
        m_nWorldTimer = (int)((double)m_nWorldTimer - fElapsed * 1000.0);
        if (m_nWorldTimer <= 0)
        {
            KillEventDaemon();
            SetLifeState(3, 0xFF, 0.0f);
        }
    }
}

void CGObjMob::RegenerateHPMP()
{
    if (GetLifeState() != 1)
        return;
    if (GetMotionState() && GetMotionState() != 4)
        return;
    if (!m_byRegenHP)
        return;
    int nHP = m_pRecord->m_pRefObj->MaxContain;
    if (GetMaxHP() < 0)
    {
        NetEngineLog(0x2000001,
                     "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                     0.0, (double)GetMaxHP(), s_szGObjMobFile, 737);
        nHP = 0;
    }
    else if (nHP < 0)
    {
        Recover(0, 0, 0x10);
        return;
    }
    if (nHP >= GetMaxHP())
        nHP = GetMaxHP();
    Recover(nHP, 0, 0x10);
}

void CGObjMob::OnTick1s()
{
    FireTickEvent(31);
}

void CGObjMob::OnTick60s()
{
    FireTickEvent(20);
}

// ---------------------------------------------------------------------------------------------
// The spawn stream, the trap, the drop roll, the kill notice

void CGObjMob::WriteToStream(CByteStream* pStream, int nMode)
{
    CGObjNPC::WriteToStream(pStream, nMode);
    if (m_byNPCFlags & GOBJNPC_FLAG_SPECIAL)
    {
        pStream->Write<BYTE>(m_bySpecialKind);
        if (m_bySpecialKind == 1)
        {
            int nCur = 1000 * GetCurHP();
            pStream->Write<DWORD>((DWORD)(nCur / GetMaxHP()));
        }
        else if (m_bySpecialKind == 2)
        {
            pStream->Write<DWORD>((DWORD)m_bySummonValue);
        }
        else
        {
            pStream->Write<DWORD>(0);
        }
    }
    pStream->Write<BYTE>(m_byRarity);
    if (IsThiefMonster() || IsHunterMonster())
        pStream->Write<BYTE>((BYTE)m_dwRandom);
}

int CGObjMob::REH_OnTrapped(DWORD dwArg1, DWORD_PTR dwArg2, DWORD_PTR dwArg3)
{
    GOBJ_PLACE* pPlace = (GOBJ_PLACE*)dwArg2;
    if (pPlace)
        *pPlace = GetPlace();
    WORD* pwAngle = (WORD*)dwArg3;
    if (pwAngle)
    {
        float fAngle = GameMath_Atan2(m_vDir.z, m_vDir.x);
        *pwAngle = (WORD)(int)(fAngle * 57.295780181884766);
    }
    CMsg* pMsg = GameMsg_Alloc(0x330F);
    pMsg->WriteBytes(&dwArg1, 4);
    pMsg->WriteBytes(&m_dwGameID, 4);
    SendToRegion(this, pMsg);
    SetLifeState(3, 0xFF, 0.0f);
    return 1;
}

BOOL CGObjMob::CanDropItem(CGObjChar* pChar, CGItem* pItem)
{
    if (!pChar || !pChar->IsPC())
        return 0;
    int nChance = 100;
    int nLevel = pChar->GetMaxLevel();
    if (nLevel - GetLevel() > 6)
    {
        int nDiff = nLevel - GetLevel();
        nChance = (int)((1.0 - nDiff * 0.03999999910593033) * 100.0);
    }
    float fRate = static_cast<CGObjPC*>(pChar)->m_fDropRate;
    if (fRate == 0.0f)
        return 0;
    int nValue = (int)((double)fRate * (double)nChance);   // fimul
    if (m_bWorldTimer)
        nValue *= 4;
    if (nValue > 0 && nValue >= 100)
        nValue = 100;
    return rand() % 101 <= nValue;
}

int CGObjMob::DropItems(CGObjChar* pChar)
{
    CManager_D6A9B4* pMgr = GetSingleton_D6A9B4();
    if (pMgr->GetEntryValue20(GetRefObjID()) == 1)
        return 0;
    if (GetMonsterClass() == MOB_CLASS_UNIQUE && pChar)
    {
        CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
        GOBJ_POSITION pos;
        if (!pWorldMgr->IsUniqueSpawnMsgControlled(GetWorldID(&pos)->wGameWorldID) &&
            pChar->IsGM() != 1)
        {
            CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
            pMsg->SetOpcode(0x7808);
            DWORD dwRefObjID = GetRefObjID();
            WORD wKind = 0x0C06;
            WORD wOpcode = 0x300C;
            pMsg->WriteBytes(&wOpcode, 2);
            pMsg->WriteBytes(&wKind, 2);
            pMsg->WriteBytes(&dwRefObjID, 4);
            const char* pszName;
            if (pChar->IsPC())
                pszName = (pChar->GetJobState() == 4) ? pChar->GetCharName() : pChar->GetNickName();
            else
                pszName = "???";
            *pMsg << pszName;
            CMainProcess::SendToShardManager(pMsg);
        }
    }
    return CGObjNPC::DropItems(pChar);
}

// ---------------------------------------------------------------------------------------------
// The event daemon of the monster

std::string CGObjMob::GetDaemonName()
{
    return std::string(m_strDaemonName, 0, std::string::npos);
}

CEDA_ObjSpawner* CGObjMob::FindEventDaemon()
{
    if (m_strDaemonName.size() == 0)
        return NULL;
    std::string strName = GetDaemonName();
    GetSingleton_CEventDaemonMgr();
    return static_cast<CEDA_ObjSpawner*>(CGEventDaemon::FindFirstActionByName(&strName));
}

void CGObjMob::KillEventDaemon()
{
    CEDA_ObjSpawner* pSpawner = FindEventDaemon();
    if (!pSpawner)
        return;
    pSpawner->FinishPandora();
    std::string strName = GetDaemonName();
    GetSingleton_CEventDaemonMgr();
    CGEventDaemon::KillByName(&strName);
}

void CGObjMob::RegisterSummonedMobDeadHandler()
{
    CEVENTHandler* pHandler = new PANDORA_BOX_100LV::OnSummonedMobDead;
    GetEventHandlers()->AddHandler(0, 1, pHandler, NULL);
}

void CGObjMob::RegisterPandoraDeadHandler()
{
    m_byNPCFlags |= GOBJNPC_FLAG_SPECIAL;
    m_bySpecialKind = 1;
    CEVENTHandler* pHandler = new PANDORA_BOX_100LV::OnPandoraDead;
    GetEventHandlers()->AddHandler(0, 1, pHandler, NULL);
}

void CGObjMob::SetSummoned(BYTE byValue)
{
    m_byNPCFlags |= GOBJNPC_FLAG_SPECIAL;
    m_bySpecialKind = 2;
    m_bySummonValue = byValue;
}

BYTE CGObjMob::GetSummonedValue()
{
    if ((m_byNPCFlags & GOBJNPC_FLAG_SPECIAL) && m_bySpecialKind == 2)
        return m_bySummonValue;
    return 0;
}

// ---------------------------------------------------------------------------------------------
// The monster pair

BOOL CGObjMob::HasLinkedMob()
{
    return m_pLinkedMob != NULL;
}

void CGObjMob::LinkMob(BYTE byType, CGObjMob* pPartner)
{
    if (m_pLinkedMob)
        return;
    m_pLinkedMob = pPartner;
    m_byLinkType = byType;
}

void CGObjMob::UnlinkMob()
{
    m_pLinkedMob = NULL;
}

void CGObjMob::BreakMobLink(INT_PTR nArg1)
{
    if (m_byLinkType == MOB_LINK_SHARE_DEATH)
    {
        m_pLinkedMob->UnlinkMob();
        int nMaxHP = m_pLinkedMob->GetMaxHP();
        m_pLinkedMob->TakeDamage(nArg1, nMaxHP, 0, 1, 0);
        UnlinkMob();
        return;
    }
    if (m_byLinkType == MOB_LINK_UNLINK)
        m_pLinkedMob->UnlinkMob();
    UnlinkMob();
}

// GObjChar.h: the calls of CGObjChar::vf306 / vf390 (the object is a monster).
BOOL CGObjMob::Sub4C2700()
{
    CGObjChar* pMob = this;
    return ((CGObjMob*)pMob)->HasLinkedMob();
}

void CGObjMob::Sub4C2730()
{
    CGObjChar* pMob = this;
    ((CGObjMob*)pMob)->UnlinkMob();
}

namespace PANDORA_BOX_100LV
{

// ---------------------------------------------------------------------------------------------
// PANDORA_BOX_100LV


int OnSummonedMobDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    DWORD dwArg2 = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    pArg->Read(&dwArg2, 4);
    CGObj* pObj = (CGObj*)dwObj;
    if (pObj && pObj->IsMonster())
    {
        CEDA_ObjSpawner* pSpawner = ((CGObjMob*)pObj)->FindEventDaemon();
        if (pSpawner)
        {
            EDA_SpawnGObj* pSpawn = pSpawner->GetSpawnData();
            if (pSpawn)
                --pSpawn->m_by274;
        }
    }
    return 2;
}

int OnPandoraDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    DWORD dwArg2 = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    pArg->Read(&dwArg2, 4);
    CGObj* pObj = (CGObj*)dwObj;
    if (pObj && pObj->IsMonster())
        ((CGObjMob*)pObj)->KillEventDaemon();
    return 2;
}

}  // namespace PANDORA_BOX_100LV
