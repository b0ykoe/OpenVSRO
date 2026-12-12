#include "SR_GameServer/GObjNPC.h"

#include <string.h>

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/GItemEquip.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"

#include <map>
#include <string>
#include <vector>
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/Formulae.h"
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemExpendable.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/Party.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include "SR_GameServer/AITactics.h"
#include "SR_GameServer/GObjCOS.h"                // CGObjCOS::GetOwner

// The slots of CGObjNPC in the GS30 range (0x4C3F60 .. 0x4C4BE0): the death of an NPC (slot
// 311), the drop of its inventory (398), the experience of its damage map (399) and the chat by
// proxy (169 / 170). The class is in GObjNPC.h.
// ---------------------------------------------------------------------------------------------
// Provided by the CGObjPC parts (GS33 ..), the party part (GS67) and a later part.

// ---------------------------------------------------------------------------------------------
// The parameters of the reference object

// The DWORD columns of the reference object go into the parameters as unsigned values.
static inline float RefDword_ToFloat(int nValue)
{
    return (float)(unsigned int)nValue;
}

// The resistance columns that go into the lists of the skill block (index, Resist[] entry):
// the entries 12 and 23 are skipped.
static const int s_anResistIndex[17] =
{
    6, 7, 8, 9, 10, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 24,
};

// The kill calls (sub_4EB6B0, sub_4EA230, slot 420, sub_5BCA60): GObjNPC.h.
// sub_845E30: CInstanceItem::StartPackedRentMeter (ServerCommon/InstanceRecords.h).

namespace
{

    // The share of one player or party (the value of the local map of slot 399, 0x18 bytes;
    // node +0x10).
    struct NPC_EXP_SHARE
    {
        BYTE        bParty;         // +00 pTarget is the party of a player
        BYTE        pad01[3];
        const BYTE* pTarget;        // +04 the player, or its party
        DWORD       dwDamage;       // +08 the damage of the share
        DWORD       dw0C;           // +0C never set (stack garbage in the original)
        CGObjChar*  pBest;          // +10 the member of the biggest single damage
        DWORD       dwBestDamage;   // +14
    };

    typedef std::map<const BYTE*, NPC_EXP_SHARE> NPCExpShareMap;

}  // namespace

// sub_4C4820 (player in eax, NPC in edi, damage pushed): the experience of one player: 3 % more
// per other party member, halved for a party-support monster below the player's level.
void CGObjNPC::GiveExpToPC(CGObjChar* pPC, DWORD dwDamage)
{
    float fRate = 1.0f;
    // 0x4C4833: (sub_4EA230 - 1) * 0.03f (a double, 0xB45DC8) + 1.0.
    if (static_cast<CGObjPC*>(pPC)->GetParty())
        fRate = (float)((double)(static_cast<CGObjPC*>(pPC)->GetPartyMemberCount() - 1) *
                        (double)0.03f + 1.0);
    if (IsMonster() && IsPartySupportMonster())
    {
        if (!g_pFormulae)
            BSAssertFail();
        int nPCLevel = pPC->GetLevel();
        fRate = CFormulae::GetReachedRate(GetLevel(), nPCLevel) * fRate;  // sub_410FD0
    }
    static_cast<CGObjPC*>(pPC)->GainKillExp(this, dwDamage, fRate, -1);
}

// Record 0xADEB54: name 0xAEE418, size 0x1CD8, no factory, base CGObjChar (0xADEB7C).
BS_IMPLEMENT_RUNTIME_CLASS(CGObjNPC, NULL, NULL, &CGObjChar::classCGObjChar)

// ---------------------------------------------------------------------------------------------
// Construction, reset, initialisation, release

CGObjNPC::CGObjNPC()
{
    m_abLifeState[0] = 0;
    m_abLifeState[1] = 0;
    m_abLifeState[2] = 0;
    m_abLifeState[3] = 0;
    m_abLifeState[4] = 0;
    m_abLifeState[5] = 0;
    m_pLifeState = m_abLifeState;
}

CGObjNPC::~CGObjNPC()
{
}

void CGObjNPC::Reset()
{
    CGObjChar::Reset();
    m_byNPCFlags = 0;
    m_bySpecialKind = 0;
}

BOOL CGObjNPC::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                          DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    BOOL bResult = CGObjChar::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5);
    if (!bResult)
        return bResult;
    return m_SkillBlock.LearnDefaultSkills(this) != 0;
}

void CGObjNPC::Release()
{
    m_byNPCFlags = 0;
    m_bySpecialKind = 0;
    m_strName.clear();
    m_abLifeState[0] = 0;
    m_abLifeState[1] = 0;
    m_abLifeState[2] = 0;
    m_abLifeState[3] = 0;
    m_abLifeState[4] = 0;
    m_abLifeState[5] = 0;
    m_mapDamage.clear();
    CGObjChar::Release();
}

// ---------------------------------------------------------------------------------------------
// The spawn stream: name and interactions

BOOL CGObjNPC::SetCharName(const char* pszName)
{
    m_byNPCFlags |= GOBJNPC_FLAG_NAME;
    m_strName.assign(pszName, strlen(pszName));
    // The original returns the string (never NULL).
    return TRUE;
}

int CGObjNPC::AddAvailableInteraction(DWORD dwArg1)
{
    m_byNPCFlags |= GOBJNPC_FLAG_INTERACTION;
    return CGObjChar::AddAvailableInteraction(dwArg1);
}

void CGObjNPC::WriteToStream(CByteStream* pStream, int nMode)
{
    if (nMode != 2)
        BSAssertFail();
    m_pRecord->Write(pStream, nMode);
    WriteStateToStream(pStream, nMode);
    pStream->Write<BYTE>(m_byNPCFlags);
    if (m_byNPCFlags & GOBJNPC_FLAG_NAME)
        pStream->WriteString(m_strName.c_str());
    if (m_byNPCFlags & GOBJNPC_FLAG_INTERACTION)
    {
        pStream->Write<BYTE>((BYTE)m_setInteraction.size());
        for (std::set<BYTE>::const_iterator it = m_setInteraction.begin();
             it != m_setInteraction.end(); ++it)
        {
            pStream->Write<BYTE>(*it);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Command source, vital info, slot 333

BOOL CGObjNPC::SetCmdSource(CCmdSource* pSource)
{
    BOOL bResult = CGObjChar::SetCmdSource(pSource);
    if (!bResult)
        return bResult;
    if (m_WorldContext.m_wRegionID == 0)            // +0x84
        BSAssertFail();
    ((AI::CTactics*)pSource)->Start();
    return TRUE;
}

void CGObjNPC::WriteVitalInfo(BYTE byMode, CMsg* pMsg)
{
    byMode &= 0xFD;
    pMsg->WriteBytes(&byMode, 1);
    BYTE byFlags = byMode;
    if (byFlags & 1)
    {
        DWORD dwHP = (DWORD)GetCurHP();
        pMsg->WriteBytes(&dwHP, 4);
    }
    if (byFlags & 4)
        m_AbnormalStatus.WriteVitalInfo(pMsg);
}

void CGObjNPC::LoadRefParams(DWORD dwArg1)
{
    // The record's RefObjID column (+0x28) must name its reference object.
    if (((CInstanceCOS*)m_pRecord)->RefCharID != m_pRecord->m_pRefObj->ID)
        BSAssertFail();
    IsVehicle();                                    // the result is not used (as the original)

    m_Param.Set(0, 0, 0, (float)(int)GetCharRecord()->GetLevel());

    RefObjChar* pRef = (RefObjChar*)m_pRecord->m_pRefObj;
    WORD wSpeed1 = pRef ? pRef->Speed1 : 0;
    m_Param.Set(0x17, 0, 0, (float)(int)wSpeed1);
    pRef = (RefObjChar*)m_pRecord->m_pRefObj;
    WORD wSpeed2 = pRef ? pRef->Speed2 : 0;
    m_Param.Set(0x18, 0, 0, (float)(int)wSpeed2);

#define NPC_REF() ((RefObjChar*)m_pRecord->m_pRefObj)
    m_Param.Set(3, 0, 0, RefDword_ToFloat(NPC_REF()->MaxHP));
    m_Param.Set(4, 0, 0, RefDword_ToFloat(NPC_REF()->MaxMP));
    m_Param.Set(5, 0, 0, RefDword_ToFloat(NPC_REF()->PD));
    m_Param.Set(6, 0, 0, RefDword_ToFloat(NPC_REF()->MD));
    m_Param.Set(0x0B, 0, 0, RefDword_ToFloat(NPC_REF()->HR));
    m_Param.Set(0x0C, 0, 0, RefDword_ToFloat(NPC_REF()->CHR));
    m_Param.Set(9, 0, 0, RefDword_ToFloat(NPC_REF()->ER));
    m_Param.Set(0x0A, 0, 0, RefDword_ToFloat(NPC_REF()->BR));
    m_Param.Set(7, 0, 0, RefDword_ToFloat(NPC_REF()->PAR));
    m_Param.Set(8, 0, 0, RefDword_ToFloat(NPC_REF()->MAR));
    m_Param.Set(0x21, 0, 0, 15.0f);
    m_Param.Set(0x1B, 0, 0, RefDword_ToFloat(NPC_REF()->Resist[0]));
    m_Param.Set(0x1C, 0, 0, RefDword_ToFloat(NPC_REF()->Resist[1]));
    m_Param.Set(0x1E, 0, 0, RefDword_ToFloat(NPC_REF()->Resist[2]));
    m_Param.Set(0x1D, 0, 0, RefDword_ToFloat(NPC_REF()->Resist[3]));
    m_Param.Set(0x1F, 0, 0, RefDword_ToFloat(NPC_REF()->Resist[4]));
    m_Param.Set(0x20, 0, 0, RefDword_ToFloat(NPC_REF()->Resist[5]));
    for (int i = 0; i < 17; ++i)
    {
        m_SkillBlock.AddItemResist(i, (DWORD)NPC_REF()->Resist[s_anResistIndex[i]], this);
    }
#undef NPC_REF

    if (dwArg1 == 1)
        m_Param.Update();
    m_Param.Set(0x8C, 0, 0, 100.0f);
}

// ---------------------------------------------------------------------------------------------
// Regeneration

void CGObjNPC::RegenerateHPMP()
{
    if (GetLifeState() != 1 || (m_AbnormalStatus.m_dwMask & 0x20))
        return;
    if (GetMotionState() && GetMotionState() != 4)
        return;
    int nHP = 0;
    int nMP = 0;
    if (m_byRegenHP)
        nHP = (int)((double)GetMaxHP() * 0.01600000075995922);
    if (m_byRegenMP)
        nMP = (int)((double)GetMaxMP() * 0.01600000075995922);
    Recover(nHP, nMP, 0x10);
}

// sub_4C48D0 / sub_4C4940: one body each for CGObjNPC and CGObjPC (slots 169 / 170 of both
// vftables; the linker folded the identical code).
BOOL CGObjChar::SendProxyChat(DWORD_PTR dwText)
{
    const std::string* pText = (const std::string*)dwText;
    if (pText->size())
    {
        CMsg* pMsg = GameMsg_Alloc(0x3026);                             // sub_430A00
        BYTE byKind = 13;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&m_dwGameID, 4);
        *pMsg << pText->c_str();
        CGObj::SendToRegion(this, pMsg);                                  // sub_484D90
    }
    // The original leaves eax; no caller of slots 169 / 170 (ChattingByProxy / ChattingByProxyArg)
    // reads it.
    return 0;
}

BOOL CGObjChar::SendProxyChatArgs(DWORD_PTR dwText, DWORD_PTR dwArgs)
{
    const std::string* pText = (const std::string*)dwText;
    const std::vector<GOBJ_PROXY_CHAT_ARG>& vecArg =
        *(const std::vector<GOBJ_PROXY_CHAT_ARG>*)dwArgs;
    if (!pText->size() || vecArg.empty())
        return 0;

    CMsg* pMsg = GameMsg_Alloc(0x3026);
    BYTE byValue = 15;
    pMsg->WriteBytes(&byValue, 1);
    pMsg->WriteBytes(&m_dwGameID, 4);
    *pMsg << pText->c_str();
    byValue = (BYTE)vecArg.size();
    pMsg->WriteBytes(&byValue, 1);
    for (std::vector<GOBJ_PROXY_CHAT_ARG>::const_iterator it = vecArg.begin();
         it != vecArg.end(); ++it)
    {
        DWORD dwValue;
        switch (it->dwKind)
        {
        case 0:
            byValue = 0;
            pMsg->WriteBytes(&byValue, 1);
            pMsg->WriteBytes(&it->dwValue, 4);
            break;
        case 1:
            byValue = 1;
            pMsg->WriteBytes(&byValue, 1);
            dwValue = it->dwValue;
            pMsg->WriteBytes(&dwValue, 4);
            break;
        case 2:
        case 3:
            byValue = (BYTE)it->dwKind;
            pMsg->WriteBytes(&byValue, 1);
            dwValue = (WORD)it->dwValue;
            pMsg->WriteBytes(&dwValue, 2);
            break;
        case 4:
        case 5:
            // BUG(GS-590): kinds 4 and 5 go out as kind 3 (a WORD) followed by one BYTE.
            byValue = 3;
            pMsg->WriteBytes(&byValue, 1);
            byValue = (BYTE)it->dwValue;
            pMsg->WriteBytes(&byValue, 1);
            break;
        case 6:
            byValue = 6;
            pMsg->WriteBytes(&byValue, 1);
            pMsg->WriteBytes(&it->dwValue2, 4);
            break;
        case 7:
            byValue = 7;
            pMsg->WriteBytes(&byValue, 1);
            *pMsg << it->strValue;
            break;
        default:
            // An unknown kind asserts and returns; the message is released (the binary leaks it).
            BSAssertFail();
            g_pBSNet->ReleaseMsg(pMsg);
            return 0;
        }
    }
    CGObj::SendToRegion(this, pMsg);
    return 0;
}

BOOL CGObjNPC::ChattingByProxy(DWORD_PTR dwText)
{
    return SendProxyChat(dwText);
}

BOOL CGObjNPC::ChattingByProxyArg(DWORD_PTR dwText, DWORD_PTR dwArgs)
{
    return SendProxyChatArgs(dwText, dwArgs);
}

// CGObjPC slots 169 / 170: the same bodies (0x4C48D0 / 0x4C4940).
BOOL CGObjPC::ChattingByProxy(DWORD_PTR dwText)
{
    return SendProxyChat(dwText);
}

BOOL CGObjPC::ChattingByProxyArg(DWORD_PTR dwText, DWORD_PTR dwArgs)
{
    return SendProxyChatArgs(dwText, dwArgs);
}

void CGObjNPC::OnDeath(DWORD_PTR dwArg1)
{
    if (GetLifeState() != 2)
        return;
    CGObjChar* pKiller = DistributeExp(dwArg1);                         // slot 399
    if (pKiller && pKiller->IsPC())
        // sub_4EB6B0
        static_cast<CGObjPC*>(pKiller)->OnKillNPC(this);
    if (!m_EventHandlers.IsEventBlocked(0, 30))
    {
        CGameEventArg arg;
        arg.WritePtr(this);
        if (m_EventHandlers.Fire(0, 30, &arg) == 3)
            return;
    }
    DropItems(pKiller);                                                 // slot 398
}

int CGObjNPC::DropItems(CGObjChar* pKiller)
{
    const char* pszName = GetCharName();
    std::string strName(pszName, strlen(pszName));
    if (strName.find("_QT_", 0, 4) != std::string::npos)
        return 0;
    if (!m_Inventory.m_pOwner || m_Inventory.m_nType == -1)
        return 0;

    BOOL bRoc = CompareStringA(0x400, 0x10001, strName.c_str(), lstrlenA(strName.c_str()),
                               "MOB_RM_ROC", lstrlenA("MOB_RM_ROC")) == CSTR_EQUAL;
    int nCount = m_Inventory.m_nSize;
    // The extra gold: the configured coefficient above 1 plus parameter 0xB6 of the killer.
    float fGoldBonus = 0.0f;
    if (g_fDropGoldAmountCoef > 1.001f)
        fGoldBonus = (float)(g_fDropGoldAmountCoef - 1.0);
    if (pKiller && pKiller->IsPC())
    {
        float fParam = (float)(pKiller->GetParam(0xB6) / 100.0);
        if (fParam >= 0.000001f)
            fGoldBonus = fParam + fGoldBonus;
    }

    int nResult = 0;
    for (int i = 0; i < nCount; ++i)
    {
        CGItem* pItem = m_Inventory.PopItem(i);                         // sub_4B7F10
        if (!pItem)
            continue;
        CGObj* pItemObj = GObj_Cast(pItem);
        if (!CanDropItem(pKiller, pItem))                               // slot 397
        {
            GetSingleton_CGame()->RemoveObject(pItemObj);                                // sub_485E50
            continue;
        }
        if (pItemObj->IsGold() && fGoldBonus > 0.000001f)
        {
            DWORD dwGold = (DWORD)((const CInstanceItem*)pItemObj->m_pRecord)->Data;
            pItem->SetCount((int)((fGoldBonus + 1.0) * (double)dwGold)); // sub_49A090
        }
        nResult = 1;
        if (pKiller && pKiller->IsPC() && !pItemObj->IsSpecialty() && !bRoc)
            pItem->SetPickOwner(pKiller->GetJID());               // sub_4901B0
        ((CInstanceItem*)pItemObj->m_pRecord)->StartPackedRentMeter();  // sub_845E30
        const GOBJ_PLACE& place = GetPlace();
        GOBJ_POSITION pos;
        if (!pItem->DropToGround(*(DWORD*)GetWorldID(&pos), place.dw00, place.dw04,
                                 place.wRegionID, place.x, place.y, place.z, 5))
            GetSingleton_CGame()->RemoveObject(pItemObj);
    }
    m_Inventory.Clear2();                                               // sub_4B7DE0
    m_AvatarInventory.Clear2();
    return nResult;
}

CGObjChar* CGObjNPC::DistributeExp(DWORD_PTR dwArg)
{
    NPCExpShareMap mapShare;                                            // sub_4C4C60
    NPC_EXP_SHARE share;
    share.bParty = 0;
    share.pTarget = NULL;
    share.dwDamage = 0;
    share.dw0C = 0;
    share.pBest = NULL;
    share.dwBestDamage = 0;

    // The attackers (a COS counts for its owner) by player, or by party when the party shares
    // the experience (BYTE +0x10 bit 0).
    for (NPCDamageMap::iterator it = m_mapDamage.begin(); it != m_mapDamage.end(); ++it)
    {
        if (!it->second.dwDamage)
            continue;
        CGObjChar* pChar = CGame::FindObjectByID(it->second.dwAttackerID); // sub_485D90
        if (!pChar)
            continue;
        if (pChar->IsCOS())
            pChar = static_cast<CGObjCOS*>(pChar)->GetOwner();
        if (!pChar || !pChar->IsPC())
            continue;
        const BYTE* pParty = static_cast<CGObjPC*>(pChar)->GetParty();
        if (pParty && (((const CParty*)pParty)->m_byType & 1))
        {
            share.bParty = 1;
            share.pTarget = pParty;
        }
        else
        {
            share.bParty = 0;
            share.pTarget = (const BYTE*)pChar;
        }
        NPCExpShareMap::iterator itShare = mapShare.find(share.pTarget);
        if (itShare == mapShare.end())
        {
            share.dwDamage = it->second.dwDamage;
            share.pBest = pChar;
            share.dwBestDamage = it->second.dwDamage;
            mapShare.insert(std::make_pair(share.pTarget, share));      // sub_4C4CE0
        }
        else if (itShare->second.bParty == share.bParty
                 && itShare->second.pTarget == share.pTarget)
        {
            itShare->second.dwDamage += it->second.dwDamage;
            if (itShare->second.dwBestDamage < it->second.dwDamage)
            {
                itShare->second.pBest = pChar;
                itShare->second.dwBestDamage = it->second.dwDamage;
            }
        }
    }

    // The share of the biggest damage names the killer.
    DWORD dwMax = 0;
    const NPC_EXP_SHARE* pMax = NULL;
    for (NPCExpShareMap::iterator it = mapShare.begin(); it != mapShare.end(); ++it)
    {
        if (it->second.dwDamage > dwMax)
        {
            pMax = &it->second;
            dwMax = it->second.dwDamage;
        }
    }
    CGObjChar* pKiller = NULL;
    if (pMax)
        pKiller = pMax->pBest;

    for (NPCExpShareMap::iterator it = mapShare.begin(); it != mapShare.end(); ++it)
    {
        if (it->second.bParty)
            ((CParty*)it->second.pTarget)->ShareKillExp(pKiller, this, it->second.dwDamage,
                                                           (WORD*)dwArg);
        else
            GiveExpToPC((CGObjChar*)it->second.pTarget, it->second.dwDamage);
    }
    return pKiller;
}
