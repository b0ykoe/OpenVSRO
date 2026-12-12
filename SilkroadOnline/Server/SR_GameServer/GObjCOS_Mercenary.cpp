#include "SR_GameServer/GObjCOS_Mercenary.h"

#include <string>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/TimeSpan.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/Transaction.h"

#include <string.h>
#include "SR_GameServer/GObjCOS_Pet.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/GStorageOP.h"
#include "BSNet/Msg.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/RefDataShop.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/OpenMarketAgent.h"

namespace
{

// flt_B462B0 (0x420C0000 in the binary): the value of every guild bonus parameter.
const float MERCENARY_GUILD_BONUS = 35.0f;

// The parameters of the guild bonus bits of slot 403: bit 0 four parameters 0x84 .. 0x87, bit 1
// 0x80 .. 0x83 (kind 0), bit 2 0x0B and 0x09, bit 3 0x03 and 0x19 (kind 1).
struct MERCENARY_BONUS
{
    BYTE    byBit;
    int     nKind;
    WORD    awID[4];
    int     nCount;
};

const MERCENARY_BONUS s_aBonus[] =
{
    { 1, 0, { 0x84, 0x85, 0x86, 0x87 }, 4 },
    { 2, 0, { 0x80, 0x81, 0x82, 0x83 }, 4 },
    { 4, 1, { 0x0B, 0x09, 0, 0 }, 2 },
    { 8, 1, { 0x03, 0x19, 0, 0 }, 2 },
};

}  // namespace

BS_IMPLEMENT_RUNTIME_CLASS(CGObjCOS_Mercenary, NULL, NULL,
                           &CGObjCOS_Summoned::classCGObjCOS_Summoned)

// Pool 0xCD38A0 (ctor sub_4DA400, dtor sub_4DA4D0); sub_4D9650 is the getter.
GOBJCOS_IMPLEMENT_POOL(CGObjCOS_Mercenary, GObjPool_New1_2_3_5)

CGObjCOS_Mercenary::CGObjCOS_Mercenary()
{
}

CGObjCOS_Mercenary::~CGObjCOS_Mercenary()
{
}

// CGObjCOS::Initialize (inlined in the original) and slot 403 (0) when it succeeds.
BOOL CGObjCOS_Mercenary::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                                    DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObjCOS::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return FALSE;
    ApplyOwnerGuildBonus(FALSE);
    return TRUE;
}

BS_IMPLEMENT_RUNTIME_CLASS(CGObjCOS_Captured, NULL, NULL,
                           &CGObjCOS_Summoned::classCGObjCOS_Summoned)

// Pool 0xCD3900 (ctor sub_4DA630, dtor sub_4DA700); sub_4D9C90 is the getter.
GOBJCOS_IMPLEMENT_POOL(CGObjCOS_Captured, GObjPool_New1_2_3_6)

CGObjCOS_Captured::CGObjCOS_Captured()
{
}

CGObjCOS_Captured::~CGObjCOS_Captured()
{
}

void CGObjCOS_Mercenary::Release()
{
    CGObjCOS_Summoned::Release();
}

// Mode 1 as the other summoned classes but without the owner ID. Else CGObjNPC's, then the
// owner: guild name ("Unknown" without guild member or owner), job state (4 without owner),
// state block byte 0x0C, reference object ID and game ID (0 each without owner).
void CGObjCOS_Mercenary::WriteToStream(CByteStream* pStream, int nMode)
{
    if (nMode == 1)
    {
        WriteRecordAndInventory(pStream);
        return;
    }

    CGObjNPC::WriteToStream(pStream, nMode);
    std::string strGuild;
    strGuild.assign("Unknown", 7);
    BYTE byJobState = 4;
    BYTE byState0C = 0;
    DWORD dwRefObjID = 0;
    CGObjPC* pOwner = (CGObjPC*)m_pOwner;
    if (pOwner)
    {
        if (pOwner->m_pGuildMember)
            pOwner->GetGuildName(&strGuild);
        byJobState = pOwner->GetJobState();
        byState0C = pOwner->m_pLifeState[0x0C];
        dwRefObjID = pOwner->GetRefObjID();
    }
    pStream->WriteString(strGuild.c_str());
    pStream->Write<BYTE>(byJobState);
    pStream->Write<BYTE>(byState0C);
    pStream->Write<DWORD>(dwRefObjID);
    DWORD dwOwnerID = 0;
    if (m_pOwner)
        dwOwnerID = m_pOwner->m_dwGameID;
    pStream->Write<DWORD>(dwOwnerID);
}

// The rent end (RentEndTime of the COS record, seconds included) minus now; at 0 or less the
// owner logs operation 0x53 and releases the mercenary (reason 2), which forgets its owner.
void CGObjCOS_Mercenary::OnTick30s()
{
    if (!m_pOwner)
        return;
    CDateTime now = CDateTime::GetCurrent();
    const TIMESTAMP_STRUCT& end = ((CInstanceCOS*)m_pRecord)->RentEndTime;
    CDateTime timeEnd(end.year, end.month, end.day, end.hour, end.minute, end.second);
    if ((timeEnd - now).m_lSpan > 0)
        return;

    GetSingleton_CLogBuilder()->LogChar(NULL, (CGObjPC*)m_pOwner, 0x53, 1, 0);
    DWORD dwReason = 2;
    ((CGObjPC*)m_pOwner)->ReleaseCOS(&dwReason, 1, 0, m_dwGameID);
    m_pOwner = NULL;
}

// The guild bonus bits of the owner (sub_4EA670): with bits, each set bit adds its parameters
// (key this, value 35); without bits and bRemoveWithout every parameter of this key is
// removed; the parameters are updated either way except for no bits without bRemoveWithout.
void CGObjCOS_Mercenary::ApplyOwnerGuildBonus(BOOL bRemoveWithout)
{
    BYTE byFlags = ((CGObjPC*)m_pOwner)->GetGuildMercenaryFlags();
    if (!byFlags)
    {
        if (bRemoveWithout)
        {
            m_Param.RemoveFromAllAndNotify((DWORD_PTR)this);
            m_Param.Update();
        }
        return;
    }
    for (int i = 0; i < _countof(s_aBonus); ++i)
    {
        if (!(byFlags & s_aBonus[i].byBit))
            continue;
        for (int j = 0; j < s_aBonus[i].nCount; ++j)
            m_Param.Set(s_aBonus[i].awID[j], s_aBonus[i].nKind, (DWORD_PTR)this,
                        MERCENARY_GUILD_BONUS);
    }
    m_Param.Update();
}

BS_IMPLEMENT_RUNTIME_CLASS(CGObjCOS_Follower, NULL, NULL,
                           &CGObjCOS_Summoned::classCGObjCOS_Summoned)

// Pool 0xCD3960 (ctor sub_4DA860, dtor sub_4DA930); sub_4D9FE0 is the getter.
GOBJCOS_IMPLEMENT_POOL(CGObjCOS_Follower, GObjPool_New1_2_3_7)

CGObjCOS_Follower::CGObjCOS_Follower()
{
}

CGObjCOS_Follower::~CGObjCOS_Follower()
{
}

void CGObjCOS_Captured::Reset()
{
    CGObjCOS_Summoned::Reset();
}

void CGObjCOS_Captured::Release()
{
    CGObjCOS_Summoned::Release();
}

// Mode 1 as the other summoned classes; else CGObjNPC's and the name of the owner ("Unknown"
// without one). The owner's game ID (0 without) follows in both modes.
void CGObjCOS_Captured::WriteToStream(CByteStream* pStream, int nMode)
{
    if (nMode == 1)
    {
        WriteRecordAndInventory(pStream);
    }
    else
    {
        CGObjNPC::WriteToStream(pStream, nMode);
        std::string strName;
        strName.assign("Unknown", 7);
        if (m_pOwner)
        {
            const char* pszName = GetOwnerName();                   // sub_4D1C90
            strName.assign(pszName, strlen(pszName));
        }
        pStream->WriteString(strName.c_str());
    }
    DWORD dwOwnerID = 0;
    if (m_pOwner)
        dwOwnerID = GObj_Cast(m_pOwner)->m_dwGameID;
    pStream->Write<DWORD>(dwOwnerID);
}

int CGObjCOS_Captured::FollowOwner()
{
    if (m_pCmdSource && m_pOwner)
        return SendOwnerEvent(3);
    BSAssertFail();
    return SetLifeState(3, 0xFF, 0.0f);
}

void CGObjCOS_Summoned::WriteToStreamWithOwner(CByteStream* pStream, int nMode)
{
    if (nMode == 1)
        WriteRecordAndInventory(pStream);
    else
        CGObjNPC::WriteToStream(pStream, nMode);
    DWORD dwOwnerID = 0;
    if (m_pOwner)
        dwOwnerID = GObj_Cast(m_pOwner)->m_dwGameID;
    pStream->Write<DWORD>(dwOwnerID);
}

void CGObjCOS_Follower::Reset()
{
    CGObjCOS_Summoned::Reset();
}

void CGObjCOS_Follower::Release()
{
    CGObjCOS_Summoned::Release();
}

void CGObjCOS_Follower::WriteToStream(CByteStream* pStream, int nMode)
{
    WriteToStreamWithOwner(pStream, nMode);
}

int CGObjCOS_Follower::DieDefault()
{
    return DieAndNotifyOwner();
}

// The event result is dropped; the body mode change is returned.
int CGObjCOS_Follower::FollowOwner()
{
    if (m_pCmdSource && m_pOwner)
    {
        SendOwnerEvent(3);
        return SetBodyMode(2, 0xFF, 0.0f, 0);
    }
    BSAssertFail();
    return SetLifeState(3, 0xFF, 0.0f);
}

BS_IMPLEMENT_RUNTIME_CLASS(CGObjCOS_Assaulter, NULL, NULL,
                           &CGObjCOS_Summoned::classCGObjCOS_Summoned)

// Pool 0xCD39C0 (ctor sub_4DAA90, dtor sub_4DAB60); sub_4DA230 is the getter.
GOBJCOS_IMPLEMENT_POOL(CGObjCOS_Assaulter, GObjPool_New1_2_3_8)

CGObjCOS_Assaulter::CGObjCOS_Assaulter()
{
}

CGObjCOS_Assaulter::~CGObjCOS_Assaulter()
{
}

// The original returns what the assert or Despawn leave in eax; 0 here.
int CGObjCOS_Summoned::DieAndNotifyOwner()
{
    if (!m_pOwner)
    {
        BSAssertFail();
        return 0;
    }
    GObj_Cast(m_pOwner)->RaiseEvent2(0x19, 0, this);
    CGObjChar::Despawn();
    return 0;
}

void CGObjCOS_Assaulter::Reset()
{
    CGObjCOS_Summoned::Reset();
}

void CGObjCOS_Assaulter::Release()
{
    CGObjCOS_Summoned::Release();
}

void CGObjCOS_Assaulter::WriteToStream(CByteStream* pStream, int nMode)
{
    WriteToStreamWithOwner(pStream, nMode);
}

int CGObjCOS_Assaulter::DieDefault()
{
    return DieAndNotifyOwner();
}

// An enemy of the COS slot that is not another assaulter (1-2-3-8) whose command source is of
// kind 9.
int CGObjCOS_Assaulter::IsEnemyDefault(DWORD_PTR dwArg1)
{
    if (!CGObjCOS::IsEnemyDefault(dwArg1))
        return 0;
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    WORD wTypeID;
    if (TypeID_Is1_2_3_8(pTarget->GetTID(&wTypeID)) == 1 &&
        pTarget->m_pCmdSource->GetKind() == 9)
        return 0;
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Helpers of the CGObjPC parts

BOOL TypeID_Is1_2_3_8(const WORD* pwTypeID)
{
    return RefTypeID_Is(*pwTypeID, 1, 1, 2, 3, 8);
}
