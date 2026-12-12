#include <winsock2.h>
#include <windows.h>
#include <math.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/GCharAutoCommandActor.h"
#include "SR_GameServer/GObjChar.h"            // Provided by GS25 (branch wt/gs25)
#include "SR_GameServer/GObjMoverByCmd.h"          // Provided by GS20b (branch wt/gs20b)
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/GameExtern.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GObjCOS.h"            // CGObjCOS::Despawn (the cart, slot 219)
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPC_Party.h"        // CParty::SendChat
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/TrainingCamp.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/UserMsgDumpMgr.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/Party.h"
#include "SR_GameServer/SkillData.h"
#include "SR_GameServer/WhisperManager.h"

// GObjCharMsg.cpp: the message slots of CGObjChar (376 .. 385; 0x4B0D70 .. 0x4B22A2, with the
// chat text reader sub_4B16A0), the scheduler callbacks the constructor registers (0x4AC6B0 ..
// 0x4AC710) and the hwan bonus lookup of the reference data. The class is declared in GObjChar.h
// (GS25).

// PFN_CHAR_MSG_HANDLER (the handler table 0xCCF110): GObjChar.h.

namespace
{

// ---------------------------------------------------------------------------------------------
// The skill request is CGCharSkillBlock::OnRequest (sub_59B7C0, GCharSkillBlock.h).
// The message count of a user (sub_527C80) and its log (sub_527D40): UserMsgDumpMgr.h.

// Slot 398 of the sender (vf382 calls it on a CGObjChar, 0x4B1981, no argument; CGObjChar itself
// has 397 slots) is CGObjPC::CheckChatLimit (0x4F0C20, GObjPC.h): > 0 the region chat is
// allowed, 0 refused with 0x200D, < 0 dropped silently. (Slot 398 of CGObjNPC / CGObjCOS is
// DropItems, another vtable.)
// The party / guild / training camp chat (sub_5BB8C0 / sub_5C36C0 / sub_5DE760), the alliance
// ID (sub_5D0E90) and the member permission (sub_5D0F80): GObjPC_Party.h, Guild.h,
// TrainingCamp.h.


// (WORD)angle / 65535 * 360 degrees in radians (0xB45C28, 0xB45C30, (float)pi / 180 0xB45E00).
inline float WordToAngle(WORD wAngle)
{
    return (float)((double)wAngle / 65535.0 * 360.0 * (double)0.017453292f);
}

}  // namespace

extern PFN_CHAR_MSG_HANDLER g_apfnCharMsgHandler[0x800];

extern WORD g_wLastCharMsgIndex;

namespace
{

// The slot of the opcode must still hold the default entry (or be empty) before its handler
// goes in.
void RegisterCharMsgHandler(WORD wOpcode, PFN_CHAR_MSG_HANDLER pfnHandler)
{
    PFN_CHAR_MSG_HANDLER& slot = g_apfnCharMsgHandler[wOpcode & 0x7FF];
    if (slot != &CGObjChar::OnUnhandledMsg && slot != NULL)
        BSAssertFail();
    slot = pfnHandler;
}

// The empty static object 0xCCF10C (right before the table) whose constructor fills the table
// (sub_4B0B70, reached from the dynamic initializer 0xACB790; it returns the object): every slot
// gets OnUnhandledMsg, then the ten requests of a character. The handlers are virtual: the
// entries are the compiler's vcall thunks (0x4B23C0 .. 0x4B2440 jmp [vftable + slot * 4]; the
// storage operation 0x7034 shares the thunk 0x51CB30 with the player's table).
struct CHAR_MSG_TABLE_INIT
{
    CHAR_MSG_TABLE_INIT()
    {
        for (int i = 0; i < 0x800; ++i)
            g_apfnCharMsgHandler[i] = &CGObjChar::OnUnhandledMsg;
        RegisterCharMsgHandler(0x7021, &CGObjChar::OnMoveRequest);          // slot 377 0x4B23E0
        RegisterCharMsgHandler(0x7022, &CGObjChar::OnMoveToPlaceRequest);   // slot 378 0x4B2410
        RegisterCharMsgHandler(0x7023, &CGObjChar::OnStopRequest);          // slot 379 0x4B2430
        RegisterCharMsgHandler(0x7024, &CGObjChar::OnTurnRequest);          // slot 380 0x4B23C0
        RegisterCharMsgHandler(0x7025, &CGObjChar::OnChatRequest);          // slot 382 0x4B2420
        RegisterCharMsgHandler(0x7070, &CGObjChar::OnSkillRequest);         // slot 383 0x4B2440
        RegisterCharMsgHandler(0x704F, &CGObjChar::OnMotionRequest);        // slot 381 0x4B23F0
        RegisterCharMsgHandler(0x7091, &CGObjChar::OnEmotionRequest);       // slot 384 0x4B23D0
        RegisterCharMsgHandler(0x7034,
                               reinterpret_cast<PFN_CHAR_MSG_HANDLER>(
                                   &CGObjChar::StorageOperation));          // slot 386 0x51CB30
        RegisterCharMsgHandler(0x7074, &CGObjChar::OnAutoCommandRequest);   // slot 385 0x4B2400
    }
};

CHAR_MSG_TABLE_INIT g_CharMsgTableInit;

}  // namespace

// ---------------------------------------------------------------------------------------------
// Slot 376 and the unknown messages

// CGObjChar::vf376 (0x4B0D70): the handler of the opcode; opcodes with bit 0x800 are unknown.
int CGObjChar::DispatchMsg(CMsg* pMsg)
{
    WORD wOpcode = pMsg->GetOpcode();
    WORD wIndex = wOpcode & 0x7FF;
    g_wLastCharMsgIndex = wIndex;
    if ((wOpcode & 0xFFF) != wIndex)
        return OnUnhandledMsg(pMsg);
    return (this->*g_apfnCharMsgHandler[wIndex])(pMsg);
}

// sub_4B0DD0 (__thiscall): logged and dropped; the character dies (3) and a player is cut off
// (with its exchange cancelled).
int CGObjChar::OnUnhandledMsg(CMsg* pMsg)
{
    LogPrintf(0, "Unhandled Game SR_MSG: 0x%x [data size: %d]", pMsg->GetOpcode(),
              pMsg->GetPayloadSize() & 0x7FFF);
    pMsg->SkipRemaining();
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
        LogPrintf(0x2000001,
                  "unknown packet sender detected!!! will be disconnected (char_name: %s)",
                  GetCharName());
        ((CGObjPC*)this)->Disconnect(4);
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// The move messages

// CGObjChar::vf377 (0x4B0EA0): 0x7021, the move request; the move is answered with 0xB021 to the
// region.
int CGObjChar::OnMoveRequest(CMsg* pMsg)
{
    if (!m_pRegionLink)
        BSAssertFail();
    if (IsPC())
    {
        if (m_SkillBlock.m_pStoneBuff)
            return 0;
        BYTE byState = m_pLifeState[6];
        if (IsRiding() || (byState != 0 && byState != 1))
        {
            pMsg->SkipRemaining();
            return 0;
        }
    }

    GOBJ_MOVE_INFO move;
    move.x = 0;
    move.y = 0;
    move.z = 0;
    move.Read(pMsg, FALSE);
    if (move.byType != GOBJ_MOVE_BY_CMD && move.byType != GOBJ_MOVE_BY_DEST)
    {
        pMsg->SkipRemaining();
        return 0;
    }
    if (GetMotionState() == 8 || GetMotionState() == 0x10 || GetMotionState() == 0x12)
        return 0;
    if (IsCasting())
        return 0;
    DWORD dwAbnormal = this->m_AbnormalStatus.m_dwMask;
    if ((dwAbnormal & 0xC1) || (dwAbnormal & 0x4000))
        return 0;
    if (!StartMove(&move))
        return 0;
    if (IsPC() == 1)
        SetStateByte13(0);
    m_SkillBlock.EndBuffsByFlags(1, NULL);

    CMsg* pAnswer = GameMsg_Alloc(0xB021);
    pAnswer->WriteBytes(&m_dwGameID, 4);
    m_Move.Write(pAnswer, FALSE);
    BYTE bySource = 1;
    if (m_Move.byType != GOBJ_MOVE_BY_CMD)
    {
        // BUG(GS-514): the destination coordinates themselves are normalized and compared with
        // the direction, not the offset to them.
        Vector3 vDest;
        vDest.x = (float)m_Move.x;
        vDest.y = (float)m_Move.y;
        vDest.z = (float)m_Move.z;
        Vector3 vDir;
        vDir.x = m_vDir.x;
        vDir.y = m_vDir.y;
        vDir.z = m_vDir.z;
        vDest.Normalize();
        float fDot = vDir.y * vDest.y + vDir.x * vDest.x + vDir.z * vDest.z;
        if (!(acos(fDot) > (double)0.78539819f))
            bySource = 0;
    }
    pAnswer->WriteBytes(&bySource, 1);
    if (bySource)
    {
        // The source position (x10; WORDs in a field region).
        const GOBJ_PLACE& place = GetPlace();
        pAnswer->WriteBytes(&place.wRegionID, 2);
        if (place.wRegionID & 0x8000)
        {
            int nZ = (int)(place.z * 10.0);
            int nX = (int)(place.x * 10.0);
            pAnswer->WriteBytes(&nX, 4);
            pAnswer->WriteBytes(&place.y, 4);
            pAnswer->WriteBytes(&nZ, 4);
        }
        else
        {
            DWORD dwZ = (WORD)(int)(place.z * 10.0);
            DWORD dwX = (WORD)(int)(place.x * 10.0);
            pAnswer->WriteBytes(&dwX, 2);
            pAnswer->WriteBytes(&place.y, 4);
            pAnswer->WriteBytes(&dwZ, 2);
        }
    }
    SendToRegion(this, pAnswer);
    SaveLastPlace();
    SetMotionState((BYTE)((m_Move.bySpeedMode != 0) + 2), 0xFF, 0.0f);
    if (m_pCmdSource && !IsPC())
        m_pCmdSource->OnEvent(6, 0, 0);
    return 0;
}

// CGObjChar::vf378 (0x4B1210): a place (sub_4B22B0 / sub_4B2320: CMsg::Read<GOBJ_PLACE>) to move
// to with reason 7.
int CGObjChar::OnMoveToPlaceRequest(CMsg* pMsg)
{
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = 0;
    place.x = 0.0f;
    place.y = 0.0f;
    place.z = 0.0f;
    pMsg->ReadBytes((void*)&place, sizeof(place));
    MoveToPlace(place, 7);
    return 0;
}

// CGObjChar::vf379 (0x4B12A0): the stop request (angle WORD).
int CGObjChar::OnStopRequest(CMsg* pMsg)
{
    if (!m_pRegionLink)
        BSAssertFail();
    if ((IsPC() && IsRiding()) || m_Move.byType == GOBJ_MOVE_BY_DEST)
    {
        pMsg->SkipRemaining();
        return 0;
    }
    WORD wAngle = pMsg->ReadForwardOnly<WORD>();
    StopMove(WordToAngle(wAngle), 1);
    pMsg->SkipRemaining();
    return 0;
}

// CGObjChar::vf380 (0x4B1360): the turn request (angle WORD), answered with 0xB024 to the region.
int CGObjChar::OnTurnRequest(CMsg* pMsg)
{
    if (!m_pRegionLink)
        BSAssertFail();
    if (IsPC() && IsRiding())
        return 0;
    if (m_Move.byType == GOBJ_MOVE_BY_DEST && IsMoving())
    {
        pMsg->SkipRemaining();
        return 0;
    }
    WORD wAngle = pMsg->ReadForwardOnly<WORD>();
    DWORD dwAngle = wAngle;
    StopTurn(WordToAngle(wAngle));
    CMsg* pAnswer = GameMsg_Alloc(0xB024);
    pAnswer->WriteBytes(&m_dwGameID, 4);
    pAnswer->WriteBytes(&dwAngle, 2);
    SendToRegion(this, pAnswer);
    return 0;
}

// ---------------------------------------------------------------------------------------------
// The motion messages

// CGObjChar::vf381 (0x4B1450): the motion request (BYTE).
int CGObjChar::OnMotionRequest(CMsg* pMsg)
{
    BYTE byMotion = pMsg->ReadForwardOnly<BYTE>();
    ChangeMotion(byMotion);
    return 0;
}

// sub_4B1480 (character in eax): 2 / 3 walk / run, 4 sit (players) toggles with 0, 12; the change
// is sent with SendStateChange(1).
void CGObjChar::ChangeMotion(BYTE byMotion)
{
    if (IsCasting())
        return;
    // The object +0x1F0 of the skill block (+0xC20): its +0x18 -> +8 -> +0x4A4 data 1 blocks.
    Skill::sSkillActor* pObj = m_SkillBlock.m_pTransformBuff;
    if (pObj && pObj->pData && *pObj->pData->pSkill->ParamValueAt(0x4A4) == 1)
        return;
    BYTE byCur = GetMotionState();
    if (byCur == 0x12)
        return;
    if (byMotion == 4 && (!IsPC() || m_pLifeState[0x0E] == 1))
        return;
    m_AutoCommandActor.OnMotionChange(byMotion);
    if (byMotion == 4 && (byCur == 2 || byCur == 3))
        StopMove(GetMoveAngle(), 1);

    byCur = GetMotionState();
    if (byMotion == 4 && byCur == byMotion)
        byMotion = 0;
    else if (byMotion == 4 && byCur == 0)
        byMotion = 4;
    else if (byCur == byMotion)
        return;

    switch (byMotion)
    {
    case 2:
    case 3:
        if (byCur != 0 && byCur != 2 && byCur != 3)
            return;
        SetSpeedMode(byMotion != 2);
        break;
    case 0:
        if (byCur != 4)
            return;
        SetMotionState(0x12, 0, 1.5f);
        break;
    case 4:
        if (byCur)
            return;
        SetMotionState(0x12, 4, 1.5f);
        break;
    case 12:
        SetMotionState(0x0C, 0xFF, 0.0f);
        break;
    default:
        BSAssertFail();
        return;
    }
    SendStateChange(1, byMotion);
}

// ---------------------------------------------------------------------------------------------
// The chat message

// sub_4B16A0 (message in ecx, text in esi): the text of a chat request, cut to 0x80 characters
// with "..." (0xAE687C) appended.
void CGObjChar::ReadChatText(CMsg* pMsg, std::string& strText)
{
    *pMsg >> strText;
    if (strText.size() > 0x80)
    {
        strText.assign(strText.substr(0, 0x80), 0, std::string::npos);
        strText.append("...", 3);
    }
}

// CGObjChar::vf382 (0x4B1750): the chat request 0x7025 (type BYTE, index BYTE, then the texts of
// the type). Types: 1 / 3 the region (3 for a GM), 2 a whisper, 4 the party, 5 the guild, 7 the
// GM notice, 9 the stall, 10 nothing, 11 the alliance, 16 the training camp, 17 dropped; any
// other type cuts a player off. A player gets 0xB025 (1, or 2 and the error WORD; type, index).
int CGObjChar::OnChatRequest(CMsg* pMsg)
{
    if (!m_pRegionLink)
        BSAssertFail();
    if (lstrlenA(GetCharRecord()->GetName()) <= 0)
        BSAssertFail();
    if (IsPC() && ((CGObjPC*)this)->NotifyIfBlocked(0) == 1)
    {
        pMsg->SkipRemaining();
        return 0;
    }

    BOOL bAnswer = TRUE;
    WORD wResult = 1;
    std::string strText;
    std::string strTarget;
    std::string strName;
    const char* pszName = GetCharRecord()->GetName();
    strName.assign(pszName, strlen(pszName));

    BYTE byType;
    BYTE byIndex;
    pMsg->Read(byType);
    pMsg->Read(byIndex);
    if (byIndex >= 0xFF)
        BSAssertFail();

    switch (byType)
    {
    case 1:
    case 3:
        {
            if (IsGM() == 1)
            {
                byType = 3;
            }
            else
            {
                byType = 1;
                int nAllowed = static_cast<CGObjPC*>(this)->CheckChatLimit();
                if (nAllowed <= 0)
                {
                    pMsg->SkipRemaining();
                    if (nAllowed == 0)
                    {
                        CMsg* pAnswer = AllocMsgForPeer(0xB025);
                        BYTE byFailed = 2;
                        WORD wError = 0x200D;
                        pAnswer->WriteBytes(&byFailed, 1);
                        pAnswer->WriteBytes(&wError, 2);
                        pAnswer->WriteBytes(&byType, 1);
                        pAnswer->WriteBytes(&byIndex, 1);
                        SendMsgToPeer(pAnswer);
                    }
                    return 0;
                }
            }
            ReadChatText(pMsg, strText);
            CMsg* pOut = GameMsg_Alloc(0x3026);
            pOut->WriteBytes(&byType, 1);
            pOut->WriteBytes(&m_dwGameID, 4);
            *pOut << strText.c_str();
            SendToRegion(this, pOut);
            // BUG(GS-516): "@ResetQuestData" at the start of the text only calls the GM check
            // (slot 335) and drops its result; nothing is reset.
            if (strText.find("@ResetQuestData", 0) == 0 && IsPC())
                IsGM();
        }
        break;

    case 2:
        {
            if (!IsPC())
            {
                pMsg->SkipRemaining();
                return 0;
            }
            *pMsg >> strTarget;
            ReadChatText(pMsg, strText);
            if (strTarget.size() == 0)
            {
                wResult = 3;
                break;
            }
            if (strText.size() == 0)
            {
                wResult = 0x2007;
                break;
            }
            CGObjPC* pTarget = GetSingleton_CGame()->FindPCByName(strTarget.c_str());
            if ((void*)pTarget == (void*)this)
            {
                wResult = 1;
            }
            else if (pTarget)
            {
                BYTE* pMessenger = (BYTE*)&static_cast<CGObjPC*>(pTarget)->m_WhisperMgr;
                if (!pMessenger)
                    BSAssertFail();
                if (((WMGR::CWhisperManager*)pMessenger)->Find(strName) == 2)
                {
                    // Blocked by the target: the sender is told it went through.
                    wResult = 1;
                }
                else
                {
                    CMsg* pOut = GObj_Cast(pTarget)->AllocMsgForPeer(0x3026);
                    BYTE byWhisper = 2;
                    pOut->WriteBytes(&byWhisper, 1);
                    *pOut << strName.c_str();
                    *pOut << strText.c_str();
                    GObj_Cast(pTarget)->SendMsgToPeer(pOut);
                }
            }
            else
            {
                // Not on this server: to the shard manager (0x7808 carrying 0x7025), no answer.
                CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
                pOut->SetOpcode(0x7808);
                DWORD dwJID = GetJID();
                BYTE byWhisper = 2;
                WORD wOpcode = 0x7025;
                pOut->WriteBytes(&wOpcode, 2);
                pOut->WriteBytes(&byWhisper, 1);
                pOut->WriteBytes(&dwJID, 4);
                pOut->WriteBytes(&byIndex, 1);
                *pOut << strTarget.c_str();
                *pOut << strName.c_str();
                *pOut << strText.c_str();
                CMainProcess::SendToShardManager(pOut);
                bAnswer = FALSE;
            }
        }
        break;

    case 4:
        {
            void* pParty = static_cast<CGObjPC*>(this)->m_pParty;
            if (!pParty)
            {
                wResult = 0x200A;
                break;
            }
            if (GetJobState() != 4)
                strName.assign(GetNickName());
            ReadChatText(pMsg, strText);
            CParty::SendChat(strText, strName, pParty);
        }
        break;

    case 5:
        {
            CGuildCommon* pGuild = static_cast<CGObjPC*>(this)->m_pGuildMember;
            if (!pGuild)
            {
                wResult = 0x200B;
                break;
            }
            ReadChatText(pMsg, strText);
            static_cast<CGuild*>(pGuild)->SendChat(strText, strName, 5);
        }
        break;

    case 7:
        {
            if (IsGM() != 1)
            {
                wResult = 0x2008;
                break;
            }
            ReadChatText(pMsg, strText);
            CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
            pOut->SetOpcode(0x7808);
            WORD wOpcode = 0x7025;
            BYTE byNotice = 7;
            pOut->WriteBytes(&wOpcode, 2);
            pOut->WriteBytes(&byNotice, 1);
            *pOut << strText.c_str();
            CMainProcess::SendToShardManager(pOut);
        }
        break;

    case 9:
        {
            if (!static_cast<CGObjPC*>(this)->m_pStall)
            {
                wResult = 5;
                break;
            }
            if (GetJobState() != 4)
                strName.assign(GetNickName());
            ReadChatText(pMsg, strText);
            (static_cast<CGObjPC*>(this)->m_pStall)->SendChat(strName, strText);
        }
        break;

    case 10:
        pMsg->SkipRemaining();
        break;

    case 11:
        {
            CGuildCommon* pGuild = static_cast<CGObjPC*>(this)->m_pGuildMember;
            if (!pGuild)
            {
                wResult = 0x200B;
                break;
            }
            CGuildMgrCommon* pMgr = (CGuildMgrCommon*)GetSingleton_CGuildManager();
            if (!pMgr->FindAlliance(((CGuild*)pGuild)->GetAllianceIDChecked()))
            {
                wResult = 0x200C;
                break;
            }
            CInstanceGuildMember* pMaster = pGuild->m_pMasterRecord;
            if (!pMaster)
            {
                wResult = 2;
                break;
            }
            // The master of the guild, or a member with the permission bit 4.
            if ((unsigned __int64)(DWORD)pMaster->CharID != (unsigned __int64)GetID64() &&
                !CGuild::HasPermission((DWORD)GetID64(), pGuild, 4))
            {
                wResult = 0x200E;
                break;
            }
            // BUG(GS-515): the alliance text is read without the 0x80 cut of the other types.
            *pMsg >> strText;
            static_cast<CGuild*>(pGuild)->SendChat(strText, strName, 11);
        }
        break;

    case 16:
        {
            CTrainingCampCommon* pCamp = static_cast<CGObjPC*>(this)->m_pTrainingCamp;
            if (!pCamp)
            {
                wResult = 0x200F;
                break;
            }
            ReadChatText(pMsg, strText);
            CTrainingCamp::SendChat(strText, strName, pCamp);
        }
        break;

    case 17:
        pMsg->SkipRemaining();
        return 0;

    default:
        // 0, 6, 8, 12 .. 15 and above 17.
        if (IsPC() == 1)
        {
            pMsg->SkipRemaining();
            ((CGObjPC*)this)->Disconnect(4);
            return 0;
        }
        break;
    }

    pMsg->SkipRemaining();
    if (bAnswer == TRUE && IsPC() == 1)
    {
        CMsg* pAnswer = AllocMsgForPeer(0xB025);
        if (wResult == 1)
        {
            BYTE bySucceeded = 1;
            pAnswer->WriteBytes(&bySucceeded, 1);
        }
        else
        {
            BYTE byFailed = 2;
            pAnswer->WriteBytes(&byFailed, 1);
            pAnswer->WriteBytes(&wResult, 2);
        }
        pAnswer->WriteBytes(&byType, 1);
        pAnswer->WriteBytes(&byIndex, 1);
        SendMsgToPeer(pAnswer);
    }
    return 0;
}

// CGObjChar::vf383 (0x4B21B0): the skill request (0x7074 of the skill block).
int CGObjChar::OnSkillRequest(CMsg* pMsg)
{
    m_SkillBlock.OnRequest(pMsg);
    if (IsPC() == 1)
        SetStateByte13(0);
    return 0;
}

// CGObjChar::vf384 (0x4B1630): the emotion (BYTE), sent as 0x3091 to the region.
int CGObjChar::OnEmotionRequest(CMsg* pMsg)
{
    BYTE byEmotion;
    pMsg->Read(byEmotion);
    CMsg* pAnswer = GameMsg_Alloc(0x3091);
    pAnswer->WriteBytes(&m_dwGameID, 4);
    pAnswer->WriteBytes(&byEmotion, 1);
    SendToRegion(this, pAnswer);
    return 0;
}

// CGObjChar::vf385 (0x4B21E0): the automatic command request (0x7074). A player whose message
// still holds data after it is logged once (suspect users) and cut off.
int CGObjChar::OnAutoCommandRequest(CMsg* pMsg)
{
    m_AutoCommandActor.OnRequest(pMsg, FALSE);
    if (IsPC() && pMsg->m_lRefCount == 1 && pMsg->GetUnreadSize())
    {
        DWORD dwJID = GetJID();
        if (!g_pSuspectUserManager)
            BSAssertFail();
        if (!g_pSuspectUserManager->CountMsg(dwJID))
            GetSingleton_CSuspectUserManager()->LogPacket(dwJID, pMsg);
        ((CGObjPC*)this)->Disconnect(4);
    }
    pMsg->SkipRemaining();
    return 0;
}
