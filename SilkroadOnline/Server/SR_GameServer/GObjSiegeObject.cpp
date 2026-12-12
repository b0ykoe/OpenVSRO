#include "SR_GameServer/GObjSiegeObject.h"

#include <stdlib.h>
#include <strsafe.h>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/PoolObject.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/SiegeFortressMgr.h"

// The SQL statement buffer of slot 406 (StringCchPrintfA_wrap, 0xC00 characters).
static const int SIEGE_OBJECT_SQL_SIZE = 0xC00;

CChunkAllocatorST<SiegeFortressObject> SiegeFortressObject::s_Pool(NULL, 0, 500,
                                                                   "SiegeFortressObject");

CChunkAllocatorST<CGObjSiegeObject> CGObjSiegeObject::s_Pool(NULL, 0, 500, "CGObjSiegeObject");

// ---------------------------------------------------------------------------------------------
// SiegeFortressObject

// SiegeFortressObject::vf00 (0x4CCD60)
void SiegeFortressObject::Release()
{
    PoolObject_Release(this, "SiegeFortressObject");
}

// sub_4CCD30
SiegeFortressObject* SiegeFortressObject::Alloc()
{
    return PoolObject_Alloc<SiegeFortressObject>();
}

// sub_4CCD40
void SiegeFortressObject::Free(SiegeFortressObject*& pObject)
{
    PoolObject_FreePtr(pObject);
}

// ---------------------------------------------------------------------------------------------
// The stream part of CGObjNPC::WriteToStream (0x4C3CB0) after slot 293, inlined in slot 294 of
// both siege classes: the stream flags, the name (bit 0) and the available interactions (bit 1).

void CGObjNPC::WriteSiegeNPCPart(CByteStream* pStream)
{
    pStream->Write<BYTE>(m_byNPCFlags);
    if (m_byNPCFlags & 1)
        pStream->WriteString(m_strName.c_str());
    if (m_byNPCFlags & 2)
    {
        pStream->Write<BYTE>((BYTE)m_setInteraction.size());
        for (std::set<BYTE>::iterator it = m_setInteraction.begin();
             it != m_setInteraction.end(); ++it)
        {
            pStream->Write<BYTE>(*it);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// CGObjSiegeObject

BS_IMPLEMENT_RUNTIME_CLASS(CGObjSiegeObject, NULL, NULL, &CGObjNPC::classCGObjNPC)

// sub_4CCDA0 (CGObjFactory::NewObject, TypeID 1-2-4)
CGObj* GObjPool_New1_2_4()
{
    return GObjPool_New(CGObjSiegeObject::s_Pool);
}

CGObjSiegeObject::CGObjSiegeObject()
{
    m_nRemainTime = 0;
}

// The release slot of CGObjNPC (slot 214 is not overridden), then the base.
CGObjSiegeObject::~CGObjSiegeObject()
{
    CGObjNPC::Release();
}

// CGObjSiegeObject::vf213 (0x4CCDE0)
void CGObjSiegeObject::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGObjSiegeObject");
}

// CGObjSiegeObject::vf212 (0x4CCF20). CGObjNPC::Initialize learns the default skills already;
// the object learns them a second time.
BOOL CGObjSiegeObject::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                                  DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObjNPC::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return FALSE;
    if (!m_SkillBlock.LearnDefaultSkills(this))
        return FALSE;
    LoadRefParams(1);
    PostInitialize();
    if (IsSiegeObjectType2())
        m_nRemainTime = 120000;
    else if (IsSiegeObjectType3())
        m_nRemainTime = 1200000;
    return TRUE;
}

// CGObjSiegeObject::vf211 (0x4CD320)
void CGObjSiegeObject::Update(float fElapsed)
{
    CGObjChar::Update(fElapsed);
    if (!IsSiegeObjectType2() && !IsSiegeObjectType3())
        return;
    m_nRemainTime = (int)((double)m_nRemainTime - fElapsed * 1000.0);
    if (m_nRemainTime > 0)
        return;
    DWORD dwID = GetSiegeObjectID();
    if (!dwID)
    {
        LogPrintf(0x2000001, "CGObjSiegeObject::Update, SiegeObjID is 0!!!, SetLifeState( "
                             "OBJ_LIFESTATE_GONE ) has been called forcibly");
        SetLifeState(3, 0xFF, 0.0f);
        return;
    }
    CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
    pMgr->RemoveObject(GetFortressID(), dwID);
}

// CGObjSiegeObject::vf294 (0x4CCFC0): CGObjNPC's stream (inlined), then the owner guild and its
// name.
void CGObjSiegeObject::WriteToStream(CByteStream* pStream, int nMode)
{
    if (nMode != 2)
        BSAssertFail();
    m_pRecord->Write(pStream, nMode);
    WriteStateToStream(pStream, nMode);
    WriteSiegeNPCPart(pStream);

    pStream->Write<DWORD>(GetOwnerGuildID());
    CGuildManager* pGuildMgr = GetSingleton_CGuildManager();
    CGuild* pGuild = pGuildMgr->FindGuild(GetOwnerGuildID());
    // An unknown owner guild is asserted and written with an empty name.
    if (!pGuild)
        BSAssertFail();
    std::string strGuildName;
    if (pGuild)
        pGuild->GetName(strGuildName);
    pStream->WriteString(strGuildName.c_str());
}

// CGObjSiegeObject::vf313 (0x4CD290)
BYTE CGObjSiegeObject::SendVitalChange()
{
    BYTE bySent = CGObjChar::SendVitalChange();
    if (!bySent)
        return bySent;
    int nRecordHP = GetRecordHP();
    if (abs(nRecordHP - GetCurHP()) > 100)
    {
        CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
        DWORD dwID = GetSiegeObjectID();
        pMgr->SaveObject(GetFortressID(), dwID);
        SetRecordHP(GetCurHP());
    }
    return bySent;
}

// sub_4CEFE0
void CGObjSiegeObject::LoadRefParams(DWORD dwArg1)
{
    LoadSiegeRefParams(dwArg1);
}

// CGObjSiegeObject::vf400 (0x4CCCA0)
DWORD CGObjSiegeObject::GetSiegeObjectID()
{
    CInstanceSiegeFortressObject* pRecord = GetObjectRecord();
    if (!pRecord)
        return 0;
    return pRecord->ID;
}

// CGObjSiegeObject::vf401 (0x4CCCB0)
DWORD CGObjSiegeObject::GetFortressID()
{
    CInstanceSiegeFortressObject* pRecord = GetObjectRecord();
    if (!pRecord)
        return 0;
    return pRecord->FortressID;
}

// CGObjSiegeObject::vf402 (0x4CCCC0)
DWORD CGObjSiegeObject::GetOwnerGuildID()
{
    CInstanceSiegeFortressObject* pRecord = GetObjectRecord();
    if (!pRecord)
        return 0;
    return pRecord->OwnerGuildID;
}

// CGObjSiegeObject::vf403 (0x4CCCD0)
void CGObjSiegeObject::SetRecordHP(int nHP)
{
    CInstanceSiegeFortressObject* pRecord = GetObjectRecord();
    if (pRecord)
        pRecord->SetColumn(&CInstanceSiegeFortressObject::HP, nHP);
}

// CGObjSiegeObject::vf404 (0x4CCD10)
int CGObjSiegeObject::GetRecordHP()
{
    CInstanceSiegeFortressObject* pRecord = GetObjectRecord();
    if (!pRecord)
        return 0;
    return pRecord->HP;
}

// CGObjSiegeObject::vf405 (0x4CCD20)
BYTE CGObjSiegeObject::GetOwnerLevel()
{
    CInstanceSiegeFortressObject* pRecord = GetObjectRecord();
    if (!pRecord)
        return 0;
    return pRecord->OwnerLevel;
}

// CGObjSiegeObject::vf406 (0x4CD3F0)
BOOL CGObjSiegeObject::BuildDeleteQuery(std::string* pstrQuery)
{
    char szQuery[SIEGE_OBJECT_SQL_SIZE];
    if (StringCchPrintfA(szQuery, SIEGE_OBJECT_SQL_SIZE,
                         "DELETE FROM _SiegeFortressObject WHERE [ID] = %d", GetSiegeObjectID()))
    {
        BSAssertFail();
        return FALSE;
    }
    pstrQuery->assign(szQuery, strlen(szQuery));
    return TRUE;
}

// sub_4CFCE0 (also slot 409 of CGObjSiegeStruct): sub_9742D0 (CDBRecord::BuildUpdate) with every
// group; its result is passed on.
int CGObjSiegeObject::BuildUpdateQuery(std::string* pstrQuery)
{
    return m_pRecord->BuildUpdate(*pstrQuery, -1);
}
