#include "SR_GameServer/GObjPC_2.h"
#include "SR_GameServer/AITactics.h"

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerCommon/GuildCommon.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RecordT.h"
#include "ServerCommon/RefDataObj.h"         // RefTypeID_Is
#include "SR_GameServer/BattleArena.h"          // CBattleArenaManager::AreEnemies / WriteToStream
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"              // CGObjPC::GetGuildID
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/AssociationReputationMgr.h"
#include "SR_GameServer/GCharAutoCommandActor.h"
#include "SR_GameServer/GItemEquip.h"              // CGObjPC::IsInFreeBattleTeam
#include "SR_GameServer/GItemExpendable.h"         // the guild IDs
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/GObjCOS_Mercenary.h"
#include "SR_GameServer/GObjCOS_Pet.h"
#include "SR_GameServer/GObjMob.h"
#include "SR_GameServer/GObjNPC.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Region.h"
#include "SR_GameServer/GObjPC_Calls.h"           // GameWorld_RaiseEvent
#include "SR_GameServer/GObjPCState.h"             // CGObjPC::OnAttacked
#include "SR_GameServer/GObjSiegeBase.h"
#include "SR_GameServer/GObjSiegeObject.h"
#include "SR_GameServer/GObjSiegeStruct.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/Transaction.h"
#include "NavMesh_new/RegionManagerBody.h"

#include <list>
#include "BSNet/IBSNet.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "SR_GameServer/AsyncQuery_Siege.h"                 // CSiegeFortressMgr::FindFortress
#include "SR_GameServer/TriggeredActor.h"
#include "SR_GameServer/FleaMarket.h"              // CGObjPC::IsFMarketOwner
#include "SR_GameServer/GCharAbnormalStatusMgr.h"
#include "SR_GameServer/GObjPCProvidedA.h"         // CGObjPC::CloseOwnFMarket / _LeaveFMarket
// CGObjPC::ExecuteMakeStuff / _ExecuteSocketInsert
#include "SR_GameServer/Enchant_SocketStoneInserter.h"
#include "SR_GameServer/GObjPC_Teleport.h"         // CGObjPC::OnTeleportCancelReq
#include "SR_GameServer/MainProcess.h"            // the teenage flag of the shard
#include "SR_GameServer/MakeStuff.h"              // CGObjPC::ContinueMakeStuff
#include "SR_GameServer/TradeMgr.h"
#include <string>
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/Object/GObjPC_MsgHandler.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/BuyBackItem.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include "SR_GameServer/TrijobMgr.h"
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/BattleArenaInfoFlag.h"
#include "SR_GameServer/Party.h"
#include "SR_GameServer/SkillData.h"
#include "SR_GameServer/SkillData.h"              // Skill::sSkillActor (the hitm buff)

// GObjCombat.cpp: the death (306 / 307), damage (317 / 318), enemy (356 / 357) and attack check
// (394 .. 396) slots of the characters other than the player (GObjPC_Combat.cpp has those).
// The damage slots take (attacker, damage, unused, hit kind, hit info): a hit kind of 2 sends
// the damage notice 0x3058, the hit info (+0x58 the JID of its caster, +0x5C) goes on to the
// attacker's slot 322 when it is the attacker's own.

// GObjPC_Combat.cpp: the death, damage and attack check slots of the player (306 / 307,
// 317 / 318, 394 / 395), the new check slots 401 .. 413 (GObjCombat.h) and the tick slots
// 415 .. 418.

// GObjPC_Select.cpp: the select requests of a player that answer 0xB045 (the target of another
// player, the select through the world controller, the select of the siege world controller)
// and the resurrection request.

namespace
{

// The damage notice (0x3058): the game ID of the hit character and the damage.
BOOL SendDamageNotice(CGObjChar* pTo, CGObjChar* pChar, int nDamage)
{
    CMsg* pMsg = pTo->AllocMsgForPeer(0x3058);
    pMsg->WriteBytes(&pChar->m_dwGameID, 4);
    pMsg->WriteBytes(&nDamage, 4);
    return pTo->SendMsgToPeer(pMsg);
}

// The common start of CGObjChar slots 317 / 318: HP down, the last attacker, the notices and
// the attacker's slot 322. TRUE when the hit killed the character (it had HP before).
// *pnLast is what the original has in eax at the end (slot 317 returns it when the hit did not
// kill): the damage, the result of the HP change, the HP, IsChar / IsPC or the notice's send;
// after the attacker's slot 322 (void here) 0.
BOOL ApplyDamage(CGObjChar* pChar, CGObjChar* pAttacker, int nDamage, WORD wHitKind,
                 BYTE* pHitInfo, int* pnLast)
{
    int nLast = nDamage;
    if (nDamage > 0)
        nLast = pChar->OffsetHPMP(-nDamage, 0, wHitKind);               // sub_4A87D0
    BOOL bHadHP = pChar->m_nLastHP != 0;
    pChar->m_dwLastAttackerID = 0;
    BOOL bKilled = 0;
    if (bHadHP)
    {
        nLast = pChar->GetCurHP();
        if (nLast <= 0)
            bKilled = 1;
    }
    if (pAttacker)
        nLast = pAttacker->IsChar();
    if (pAttacker && nLast)
    {
        if (pHitInfo && wHitKind == 2)
        {
            if (pAttacker->IsPC())
            {
                SendDamageNotice(pAttacker, pChar, nDamage);
                if (pAttacker->GetJID() != ((const Skill::sAbnormalStatus*)pHitInfo)->dw58 ||
                    !((const Skill::sAbnormalStatus*)pHitInfo)->dwPvPValue)
                    pHitInfo = NULL;
            }
            if (pChar->IsPC())
                SendDamageNotice(pChar, pChar, nDamage);
        }
        pChar->m_dwLastAttackerID = pAttacker->m_dwGameID;
        pAttacker->OnDamageDealt((DWORD_PTR)pChar, bKilled, (DWORD_PTR)pHitInfo);
        nLast = 0;
    }
    else if (wHitKind == 2)
    {
        nLast = pChar->IsPC();
        if (nLast)
            nLast = SendDamageNotice(pChar, pChar, nDamage);
    }
    *pnLast = nLast;
    return bKilled;
}

// The world event 0x10401 / the event handlers 2 of a kill: this, the attacker.
int FireKillEvent(CGObjChar* pChar, int nKind, CGObjChar* pAttacker)
{
    CGameEventArg arg;
    arg.WritePtr(pChar);
    arg.WritePtr(pAttacker);
    return pChar->m_EventHandlers.Fire(nKind, 2, &arg);
}

// The attacker of a COS hit is its owner (CGObjCOS +0x1CD8).
CGObjChar* COSOwnerOf(CGObjChar* pChar)
{
    return ((CGObjCOS*)pChar)->m_pOwner;
}

// The damage map of an NPC (CGObjNPC slots 317 / 318): the attacker (a COS counts for its owner,
// a monster under status 16 for the caster of the status) gets the damage.
CGObjChar* AddToDamageMap(CGObjNPC* pNPC, CGObjChar* pAttacker, int nDamage)
{
    if (!pAttacker)
        return pAttacker;
    if (pAttacker->IsCOS() == 1)
        pAttacker = COSOwnerOf(pAttacker);
    if (!pAttacker)
        return pAttacker;
    DWORD dwKey = pAttacker->m_dwGameID;
    if (pAttacker->IsMonster() == 1 && (pAttacker->m_AbnormalStatus.m_dwMask & 0x10000))
        dwKey = pAttacker->m_AbnormalStatus.m_aStatus[16].dwCasterID;
    NPCDamageMap::iterator it = pNPC->m_mapDamage.find(dwKey);  // 0x4B3D50 is a find
    if (it == pNPC->m_mapDamage.end())
    {
        GOBJ_NPC_DAMAGE damage;
        damage.dwAttackerID = dwKey;
        damage.dwDamage = nDamage;
        pNPC->m_mapDamage.insert(NPCDamageMap::value_type(dwKey, damage)); // sub_52B820
    }
    else
    {
        it->second.dwDamage += nDamage;
    }
    return pAttacker;
}

// The death of a COS with an owner (CGObjCOS slots 306 / 307): the log, the owner releases
// it (kind 2) and is told it is gone.
void ReleaseFromOwner(CGObjCOS* pCOS, BYTE byOperation, DWORD dw10, DWORD_PTR dw14, BYTE byFlag)
{
    GetSingleton_CLogBuilder()->LogChar(NULL, (CGObjPC*)pCOS->m_pOwner, byOperation, dw10,
                                        dw14);
    DWORD dwReason = 2;
    ((CGObjPC*)pCOS->m_pOwner)->ReleaseCOS(&dwReason, byFlag, 1, pCOS->m_dwGameID);
    pCOS->SendRemovedToOwner();                                         // sub_4D2140
    pCOS->m_pOwner = NULL;
}

// The record ID of a dead COS is cleared (asserted when the table is not updatable). Returns
// nLast, or the assert's result (slot 306 ends with a jump to it).
int ClearCOSRecordID(CGObjCOS* pCOS, int nLast)
{
    CInstanceCOS* pRecord = (CInstanceCOS*)pCOS->m_pRecord;
    if (pRecord->ID)
    {
        if (!(CInstanceCOS::s_TableInfo.m_dwFlags & DBTABLE_UPDATE))
            return BSAssertFail();
        DBRecord_SetColumn(pRecord, CInstanceCOS::s_TableInfo, pRecord->ID, 0, 0);
    }
    return nLast;
}

// The siege structure death of slots 306 / 307 after the state check: the state and the
// fortress manager by the type of the structure.
void SiegeStructDestroyed(CGObjSiegeStruct* pStruct)
{
    CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
    DWORD dwRefEventStructID = pStruct->GetRefEventStructID();
    pMgr->Sub634F60(pStruct->GetFortressID(), dwRefEventStructID);
}

void SiegeStructDestroyedOther(CGObjSiegeStruct* pStruct)
{
    if (pStruct->IsSiegeStructType3() == 0)
        pStruct->SetState(1, 0);
    else
        pStruct->SetState(3, 0);
    if (pStruct->IsSiegeStructType5())
    {
        CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
        DWORD dwRefEventStructID = pStruct->GetRefEventStructID();
        pMgr->Sub634FD0(pStruct->GetFortressID(), dwRefEventStructID);
    }
    else
    {
        CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
        DWORD dwRefEventStructID = pStruct->GetRefEventStructID();
        pMgr->SaveStruct(pStruct->GetFortressID(), dwRefEventStructID);
    }
}

void SiegeStructStop(CGObjSiegeStruct* pStruct)
{
    if (pStruct->m_pCmdSource)
        pStruct->m_pCmdSource->OnEvent(0, 0, 0);
    pStruct->StopActions(0);
}

}  // namespace

// The skill a character uses (skill block +0x2EC).
DWORD CGObjChar::GetCurSkillID()
{
    return m_SkillBlock.m_dwLastSkillID;
}

namespace
{

// ---------------------------------------------------------------------------------------------
// The enemy slots (356 default, 357 siege): may the character (its AI) take the object as an
// enemy. dwArg1 is the object (CGObjChar*).


// The guild of a siege class (its owner guild ID).
CGuild* FindOwnerGuild(DWORD dwGuildID)
{
    return GetSingleton_CGuildManager()->FindGuild(dwGuildID);   // sub_411600
}

BOOL Refuse(WORD* pwError, WORD wError)
{
    *pwError = wError;
    return 0;
}

// The part of slots 306 / 307 that leaves the ride, the teleport and the commands.
void LeaveRideAndTeleport(CGObjPC* pPC)
{
    GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 20, pPC->m_dwLastAttackerID, 0);
    DWORD dwRideID = pPC->m_COSManager.GetRideID();                     // sub_4FD7E0
    if (dwRideID)
    {
        DWORD dwReason = 2;
        pPC->ReleaseCOS(&dwReason, 1, 0, dwRideID);
    }
    if (pPC->GetTeleportState())
    {
        CMsg msg;
        msg.Reset(0);
        msg.SetOpcode(0x705B);
        pPC->OnTeleportCancelReq(&msg);                          // sub_513EA0
    }
}

// The stall, then the trade / menu / market state (byte 6 of the state block) of a dying
// player. bOpenMarket: state 9 ends the open market search (slot 306 only).
void LeaveTradeStates(CGObjPC* pPC, BOOL bOpenMarket)
{
    if (pPC->IsFMarketOwner())
        pPC->CloseOwnFMarket(0x3C0E);
    else
        pPC->LeaveFMarket();
    BYTE byState = pPC->m_pLifeState[6];
    if (!byState)
        return;
    switch (byState)
    {
    case 1:
    case 2:
    case 7:
        if (pPC->m_dwTradeID)
        {
            GetSingleton_CTradeMgr()->CloseTradeSession(pPC->m_dwGameID, pPC->m_dwTradeID,
                                                        0x182B);
            pPC->m_dwTradeID = 0;
        }
        break;
    case 4:
        break;
    case 5:
    case 6:
        pPC->TerminateMenuReq();
        break;
    case 9:
        if (bOpenMarket)
        {
            pPC->EndOpenMarketSearch();
            break;
        }
        // BUG(GS-890): slot 307 has no case 9: a player who dies in a siege world while
        // searching the open market asserts and stays in the search.
        BSAssertFail();
        break;
    default:
        BSAssertFail();
        break;
    }
}

// The death notice (0x3011): the low byte of +0x1CB4.
BOOL SendDeathNotice(CGObjPC* pPC)
{
    CMsg* pMsg = pPC->AllocMsgForPeer(0x3011);
    pMsg->WriteBytes(&pPC->m_dw1CB4, 1);
    return pPC->SendMsgToPeer(pMsg);
}

// sub_52B760 (target in edi, player in esi; slot 394): a hunter (job state 2) may not attack a
// trader (1) of trijob state 1 and value 1 at most who carries trade goods (0x3024), nor such a
// trader a hunter (0x3006).
BOOL CheckTraderAgainstHunter(CGObjPC* pTarget, CGObjPC* pPC, WORD* pwError)
{
    if (pPC->GetJobState() == 2 && pTarget->GetJobState() == 1)
    {
        if (pTarget->IHaveTradeItem() && pTarget->m_Trijob.GetSafeTradeStatus() == 1 &&
            pTarget->GetTradeScaleLevel() <= 1)
            return Refuse(pwError, 0x3024);
    }
    else if (pPC->GetJobState() == 1 && pTarget->GetJobState() == 2 && pPC->IHaveTradeItem() &&
             pPC->m_Trijob.GetSafeTradeStatus() == 1 && pPC->GetTradeScaleLevel() <= 1)
    {
        return Refuse(pwError, 0x3006);
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The tick slots of the player (415 .. 418)


// The answer of a stored alchemy job that a dead player loses (CGObjPC slot 415): the opcode
// of the kind, {1, 1} (kind 9 {1, 1, 9}); kinds 1 / 2 send an empty 0x3156.
void SendMakeStuffAbort(CGObjPC* pPC, BYTE byKind)
{
    CMsg* pMsg = NULL;
    BYTE byOne = 1;
    BYTE byNine = 9;
    switch (byKind)
    {
    case 1:
    case 2:
        pMsg = pPC->AllocMsgForPeer(0x3156);
        break;
    case 3:
    case 8:
    case 6:
        pMsg = pPC->AllocMsgForPeer(0xB150);
        pMsg->WriteBytes(&byOne, 1);
        pMsg->WriteBytes(&byOne, 1);
        break;
    case 4:
    case 5:
        pMsg = pPC->AllocMsgForPeer(0xB151);
        pMsg->WriteBytes(&byOne, 1);
        pMsg->WriteBytes(&byOne, 1);
        break;
    case 7:
        pMsg = pPC->AllocMsgForPeer(0x34A8);
        pMsg->WriteBytes(&byOne, 1);
        pMsg->WriteBytes(&byOne, 1);
        break;
    case 9:
        pMsg = pPC->AllocMsgForPeer(0xB16A);
        pMsg->WriteBytes(&byOne, 1);
        pMsg->WriteBytes(&byOne, 1);
        pMsg->WriteBytes(&byNine, 1);
        break;
    default:
        BSAssertFail();
        return;
    }
    if (pMsg)
        pPC->SendMsgToPeer(pMsg);
}

const WORD MSG_SELECT_ACK           = 0xB045;

const WORD SELECT_ERR_TARGET        = 3;

// The abnormal state whose caster may not be selected (status 9, mask 0x200).
const int  SELECT_BLOCKING_STATUS   = 9;

const int  EVENT_KIND_PC            = 0;

// ---------------------------------------------------------------------------------------------
// The select of an object through the world controller (GS45)


}  // namespace

// 0x426F30 (first string in edi, second in esi): CompareStringA(0x400, 0) - 2, 0 when equal.
int Util_StrCompareLocale(const char* psz1, const char* psz2)
{
    int n2 = lstrlenA(psz2);
    int n1 = lstrlenA(psz1);
    return CompareStringA(0x400, 0, psz1, n1, psz2, n2) - 2;
}

namespace
{

// The error answer of the select; the original returns what sub_4E7250 leaves.
int RefuseSelect(CGObjPC* pPC, WORD wError)
{
    pPC->SendError(MSG_SELECT_ACK, wError);
    return 0;
}

}  // namespace

// The command source +0x2C -> +0x90 (the flags of the AI of a monster); 0x200: it attacks the
// objects of body mode 6 / 7.
DWORD CCmdSource::GetAIFlags()
{
    return static_cast<AI::CTactics*>(this)->m_pRef->dw90;
}

// ---------------------------------------------------------------------------------------------
// The death slots. A player not in life state 1 leaves GetLifeState's eax (the high bytes of a
// pointer and the state; 0 here).

// CGObjPC::vf306 (0x529B10): the death point (outside the worlds of sub_5F6C90), the ride, the
// commands, the stall and the trade states; a mounted body mode ends; saved, the death notice.
int CGObjPC::DieDefault()
{
    if (GetLifeState() != 1)
        return 0;
    CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
    GOBJ_POSITION pos;
    GetWorldID(&pos);
    if (!pWorldMgr->Sub5F6C90(*(DWORD*)&pos))
        SaveDeathPoint();                                    // sub_4E0330
    ResetOnDie();                                            // sub_4E67B0
    LeaveRideAndTeleport(this);
    // +0x22A0 survives the stop of the skill block only while slot 360 is set.
    DWORD dwKeep = 0;
    if (m_SkillBlock.m_pStoneBuff && m_dw22A0)
        dwKeep = m_dw22A0;
    m_AutoCommandActor.Stop(1);                                         // sub_4AD320
    m_SkillBlock.Stop(1);                                               // sub_59FF80
    m_dw22A0 = dwKeep;
    SetStateByte0D(0);
    LeaveTradeStates(this, 1);
    CGObjChar::DieDefault();
    if (GetBodyMode() == 1)
        SetBodyMode(0, 0xFF, 0.0f, 0);
    BackupData(-1, 0);
    m_AbnormalStatus.SetClearPending(1);
    return SendDeathNotice(this);
}

// ---------------------------------------------------------------------------------------------
// The death slots (306 default, 307 siege). The originals are void-like: they return what their
// last call leaves in eax. That value is returned where the call has one here; after a call
// that is void here (StopActions, BreakMobLink, SendRemovedToOwner) 0. A dead character (life
// state 2) leaves GetLifeState's eax: the high bytes of a pointer and the state; 0 here.

// CGObjChar::vf306 (0x529DE0): despawned, the death handler, the command source of a
// non-player; a player raises event 25, a monster breaks its pair link.
int CGObjChar::DieDefault()
{
    if (GetLifeState() != 2)
    {
        CGObj::Despawn();
        DWORD dwResult = 0;
        OnDeath((DWORD_PTR)&dwResult);
        if (m_pCmdSource && !IsPC())
            m_pCmdSource->OnEvent(0, 0, (WORD)dwResult);
        StopActions(0);
    }
    if (IsPC())
        RaiseEvent2(25, 0, this);
    if (IsMonster() && static_cast<CGObjMob*>(this)->Sub4C2700())
        ((CGObjMob*)this)->BreakMobLink((INT_PTR)CGame::FindObjectByID(m_dwLastAttackerID));
    // IsMonster or sub_4C2700 is 0 when BreakMobLink is not called.
    return 0;
}

// sub_52B040 (__fastcall object, player; CSiegeWorldContextController::vf13 through sub_52DA40,
// NoOp_10): the player selects the object (0xB045). A player in a state other than 0 (state 1
// with a trade excepted), with a forced target other than the object, under status 9 of the
// object, or whose event 28 is taken, gets error 3. A siege structure of type 4 / 5 of level 0
// or of type 3 in a state gets 0x6008. Answer {1, ID}; the teleport gates add their data: the
// tomb gate a BYTE (1 level 100, 2 / 3 the quests QNO_SD_MA_021 / QNO_SD_HW_008), the desert
// gates the WORDs of the guild war manager (+0x34 + +0x40, +0x4C; the thief gate refused on a
// teenage server), the Seth temple teleport two BYTEs of the INS_TEMPLE_SETH world. A character
// or structure is observed (range 320, a monster 910) with its interactions, the tax rate of a
// fortress object and the trijob data; anything else gets {2, result}.
int CGObjPC::SelectObject(CGObjChar* pObj)
{
    BYTE byState = m_pLifeState[6];
    if (byState && (byState != 1 || !m_dwTradeID))
        return RefuseSelect(this, SELECT_ERR_TARGET);
    const Skill::sSkillActor* pForced = m_SkillBlock.m_pHitmBuff;   // 'hitm': the caster is the only target
    if (pForced && pForced->pData->dwCasterID != pObj->GetGameID())
        return RefuseSelect(this, SELECT_ERR_TARGET);
    if (m_AbnormalStatus.m_dwMask & (1 << SELECT_BLOCKING_STATUS))
    {
        Skill::sAbnormalStatus status(m_AbnormalStatus.m_aStatus[SELECT_BLOCKING_STATUS]);
        if (CGame::FindObjectByID(status.dwCasterID) == pObj)
            return RefuseSelect(this, SELECT_ERR_TARGET);
    }
    if (!m_EventHandlers.IsEventBlocked(EVENT_KIND_PC, 28))
    {
        CGameEventArg arg;
        arg.WritePtr(this);
        arg.WritePtr(pObj);
        if (m_EventHandlers.Fire(EVENT_KIND_PC, 28, &arg) == 3)
            return RefuseSelect(this, SELECT_ERR_TARGET);
    }

    CMsg* pAck = AllocMsgForPeer(MSG_SELECT_ACK);
    CGObjChar* pTarget = NULL;
    WORD wResult = FindTarget(pObj->GetGameID(), &pTarget, 0);
    BYTE byResult;
    if (wResult != 1)
    {
        byResult = 2;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&wResult, 2);
        return SendMsgToPeer(pAck);
    }
    if (pTarget->IsSiegeStructType4() || pTarget->IsSiegeStructType5())
    {
        if (!pTarget->GetLevel())
        {
            g_pBSNet->ReleaseMsg(pAck);
            return RefuseSelect(this, 0x6008);
        }
    }
    else if (pTarget->IsSiegeStructType3() && ((CGObjSiegeStruct*)pTarget)->GetState())
    {
        g_pBSNet->ReleaseMsg(pAck);
        return RefuseSelect(this, 0x6008);
    }
    DWORD dwTargetID = pTarget->GetGameID();
    byResult = 1;
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwTargetID, 4);
    if (pTarget->IsTeleportGate() == 1)
    {
        if (!Util_StrCompareLocale(pTarget->GetCodeName(), "STORE_TOMB_GATE_IN"))
        {
            BYTE byGate = 0;
            if (GetLevel() >= 100)
                byGate = 1;
            if (m_QuestManager.GetAchievementCountByName((DWORD_PTR)"QNO_SD_MA_021"))
                byGate = 2;
            if (m_QuestManager.GetAchievementCountByName((DWORD_PTR)"QNO_SD_HW_008"))
                byGate = 3;
            pAck->WriteBytes(&byGate, 1);
        }
        else if (!Util_StrCompareLocale(pTarget->GetCodeName(),
                                        "STORE_DESERT_MERCHANT_HUNTER_GATE") ||
                 !Util_StrCompareLocale(pTarget->GetCodeName(), "STORE_DESERT_THIEF_GATE"))
        {
            if (GetSingleton_CMainProcess()->m_ShardInfo.bTeenage == 1 &&
                !Util_StrCompareLocale(pTarget->GetCodeName(), "STORE_DESERT_THIEF_GATE"))
            {
                g_pBSNet->ReleaseMsg(pAck);
                return RefuseSelect(this, SELECT_ERR_TARGET);
            }
            // the low WORDs of the list sizes (merchants + hunters, thieves)
            CAssociationReputationMgr* pWarMgr = GetSingleton_CGuildWarManager();
            DWORD dwCount = (WORD)((WORD)pWarMgr->m_listMerchant.size()
                                   + (WORD)pWarMgr->m_listHunter.size());
            DWORD dwValue = (WORD)pWarMgr->m_listThief.size();
            pAck->WriteBytes(&dwCount, 2);
            pAck->WriteBytes(&dwValue, 2);
        }
        else if (!Util_StrCompareLocale(pTarget->GetCodeName(), "INS_TEMPLE_SETH_TELEPORT"))
        {
            std::string strWorld("INS_TEMPLE_SETH");
            CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindByCodeName(strWorld);
            BYTE byOpen;
            BYTE byValue;
            const BYTE* pRef = pWorld ? pWorld->GetRef() : NULL;
            if (pRef)
            {
                DWORD dwKey = GameWorld_MakeKey(*(const WORD*)pRef, 1);
                byOpen = (BYTE)GetSingleton_CGameWorldMgr()->GetLayerUserCount(dwKey);
                byValue = (BYTE)((const RefGameWorld*)pRef)->WorldMaxUserCount;
            }
            else
            {
                byOpen = 0;
                byValue = 0;
                BSAssertFail();
            }
            pAck->WriteBytes(&byOpen, 1);
            pAck->WriteBytes(&byValue, 1);
        }
    }
    if (pTarget->IsChar() == 1 || pTarget->IsStruct())
    {
        m_RelationMgr.DetachFirst(0);
        if (pTarget != this)
        {
            pTarget->WriteAvailableInteractions((DWORD_PTR)this, pAck);
            if (pTarget->IsChar() && !pTarget->IsPet())
            {
                int nRange = 0x140;
                if (pTarget->IsMonster())
                    nRange = 0x38E;
                m_RelationMgr.GetRelation(0)->Observe(pTarget, 2, nRange);   // sub_4F9A90
            }
        }
        if (pTarget->HasFortressID())
        {
            DWORD dwTaxRate = pTarget->GetFortressTaxRate(0);                   // sub_4862A0
            pAck->WriteBytes(&dwTaxRate, 2);
        }
        m_Trijob.WriteSafeTradeState(pTarget, pAck);
    }
    else
    {
        byResult = 2;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&wResult, 2);
    }
    return SendMsgToPeer(pAck);
}

// CGObjPC::vf307 (0x52CDB0): the death point always; the stall of a revive after 180 ticks of
// slot 416 (+0x1CD4).
int CGObjPC::DieInSiege()
{
    if (GetLifeState() != 1)
        return 0;
    SaveDeathPoint();
    ResetOnDie();
    LeaveRideAndTeleport(this);
    m_AutoCommandActor.Stop(1);
    m_SkillBlock.Stop(1);
    m_AbnormalStatus.SetClearPending(1);
    SetStateByte0D(0);
    LeaveTradeStates(this, 0);
    CGObjChar::DieInSiege();
    BackupData(-1, 0);
    BOOL bResult = SendDeathNotice(this);
    m_dw1CD4 = 180;
    return bResult;
}

// ---------------------------------------------------------------------------------------------
// The damage slots

// CGObjPC::vf317 / vf318 (0x52AA30 / 0x52D860): the player is attacked (by the owner of an
// attacking COS), then CGObjChar's. The player itself as the attacker leaves the caller's eax
// (0 here).
INT_PTR CGObjPC::TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    CGObjChar* pAttacker = (CGObjChar*)nArg1;
    if (pAttacker == this)
        return 0;
    if (pAttacker)
    {
        if (pAttacker->IsCOS())
            pAttacker = ((CGObjCOS*)pAttacker)->m_pOwner;
        OnAttacked(pAttacker);                             // sub_4E1DF0
    }
    return CGObjChar::TakeDamageDefault((INT_PTR)pAttacker, nArg2, nArg3, nArg4, nArg5);
}

// CGObjChar::vf307 (0x52D010)
int CGObjChar::DieInSiege()
{
    if (GetLifeState() != 2)
    {
        CGObj::Despawn();
        DWORD dwResult = 0;
        OnDeath((DWORD_PTR)&dwResult);
        if (m_pCmdSource && !IsPC())
            m_pCmdSource->OnEvent(0, 0, (WORD)dwResult);
        StopActions(0);
    }
    return 0;
}

// CGObjCOS::vf306 (0x52A000, also the cart): log 101 (the last attacker, the RefObjID).
int CGObjCOS::DieDefault()
{
    int nLast = CGObjChar::DieDefault();
    if (m_pOwner)
    {
        GetSingleton_CLogBuilder();
        DWORD dwRefObjID = GetRefObjID();
        ReleaseFromOwner(this, 101, m_dwLastAttackerID, dwRefObjID, 1);
        nLast = 0;
    }
    return ClearCOSRecordID(this, nLast);
}

// CGObjCOS::vf307 (0x52D1B0): the owner first, then CGObjChar's.
int CGObjCOS::DieInSiege()
{
    if (m_pOwner)
    {
        GetSingleton_CLogBuilder();
        DWORD dwRefObjID = GetRefObjID();
        ReleaseFromOwner(this, 101, m_dwLastAttackerID, dwRefObjID, 1);
    }
    ClearCOSRecordID(this, 0);
    return CGObjChar::DieInSiege();
}

// CGObjCOS_Pet::vf306 / vf307 (0x529F70 / 0x52D120, also the gold and silk pets): dead (life
// state 2), log 215, released with flag 8.
int CGObjCOS_Pet::DieDefault()
{
    CGObjChar::DieDefault();
    int nLast = SetLifeState(2, 0xFF, 0.0f);
    if (m_pOwner)
    {
        ReleaseFromOwner(this, 215, m_dwLastAttackerID, (DWORD_PTR)this, 8);
        nLast = 0;
    }
    return nLast;
}

int CGObjCOS_Pet::DieInSiege()
{
    CGObjChar::DieInSiege();
    int nLast = SetLifeState(2, 0xFF, 0.0f);
    if (m_pOwner)
    {
        ReleaseFromOwner(this, 215, m_dwLastAttackerID, (DWORD_PTR)this, 8);
        nLast = 0;
    }
    return nLast;
}

// The body at 0x529F10 / 0x52D0C0 (CGObjCOS_Summoned slots 306 / 307, also the slot 307 of the
// follower and the assaulter): dead, released without a log.
int CGObjCOS_Summoned::DieDefault()
{
    CGObjChar::DieDefault();
    int nLast = SetLifeState(2, 0xFF, 0.0f);
    if (m_pOwner)
    {
        DWORD dwReason = 2;
        ((CGObjPC*)m_pOwner)->ReleaseCOS(&dwReason, 1, 1, m_dwGameID);
        SendRemovedToOwner();
        m_pOwner = NULL;
        nLast = 0;
    }
    return nLast;
}

int CGObjCOS_Summoned::DieInSiege()
{
    CGObjChar::DieInSiege();
    int nLast = SetLifeState(2, 0xFF, 0.0f);
    if (m_pOwner)
    {
        DWORD dwReason = 2;
        ((CGObjPC*)m_pOwner)->ReleaseCOS(&dwReason, 1, 1, m_dwGameID);
        SendRemovedToOwner();
        m_pOwner = NULL;
        nLast = 0;
    }
    return nLast;
}

// CGObjCOS_Mercenary::vf306 / vf307 (0x529ED0 / 0x52D080): log 0x53 {2, 0}, then the summoned
// body (a jump into it).
int CGObjCOS_Mercenary::DieDefault()
{
    if (m_pOwner)
        GetSingleton_CLogBuilder()->LogChar(NULL, (CGObjPC*)m_pOwner, 0x53, 2, 0);
    return CGObjCOS_Summoned::DieDefault();
}

int CGObjCOS_Mercenary::DieInSiege()
{
    if (m_pOwner)
        GetSingleton_CLogBuilder()->LogChar(NULL, (CGObjPC*)m_pOwner, 0x53, 2, 0);
    return CGObjCOS_Summoned::DieInSiege();
}

// CGObjCOS_Captured::vf306 (0x529EA0): event 25 to the owner (asserted without one).
int CGObjCOS_Captured::DieDefault()
{
    if (m_pOwner)
        return m_pOwner->RaiseEvent2(25, 0, this);
    return BSAssertFail();
}

// Slot 307: sub_5ECF60 (the stub CGameWorld::Slot37 shares; jmp to the assert, eax its result).
int CGObjCOS_Captured::DieInSiege()
{
    return BSAssertFail();
}

// CGObjSiegeObject::vf306 (0x52D260, slot 307 too): the fortress removes the object.
int CGObjSiegeObject::DieDefault()
{
    if (GetLifeState() != 2)
    {
        CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
        DWORD dwObjectID = GetSiegeObjectID();
        pMgr->RemoveObject(GetFortressID(), dwObjectID);
    }
    return 0;
}

int CGObjSiegeObject::DieInSiege()
{
    return DieDefault();
}

// CGObjSiegeStruct::vf306 (0x52A0A0)
int CGObjSiegeStruct::DieDefault()
{
    if (GetLifeState() == 2)
        return 0;
    if (IsSiegeStructType6())
    {
        SetState(1, 0);
        SiegeStructDestroyed(this);
    }
    else
    {
        SiegeStructDestroyedOther(this);
    }
    SiegeStructStop(this);
    return 0;
}

// CGObjSiegeStruct::vf307 (0x52D2B0): a structure of type 6 already in state 1 is left alone.
int CGObjSiegeStruct::DieInSiege()
{
    if (GetLifeState() == 2)
        return 0;
    if (IsSiegeStructType6())
    {
        WORD wState = GetState();
        if (wState == 1)
            return wState;
        SetState(1, 0);
        SiegeStructDestroyed(this);
    }
    else
    {
        SiegeStructDestroyedOther(this);
    }
    SiegeStructStop(this);
    return 0;
}

// ---------------------------------------------------------------------------------------------
// The damage slots (317 default, 318 siege). nArg1 the attacker, nArg2 the damage, nArg4 the hit
// kind (WORD), nArg5 the hit info. The originals are void-like: they return what their last call
// leaves in eax (3 when a handler of event 2 took the kill). That value is returned where the
// call has one here; after a call that is void here 0. Undefined (0 here): the attacker is the
// character itself in the slots that compare it first (eax is still the caller's), and a dead
// character (GetLifeState: the high bytes of a pointer and the state).

// CGObjChar::vf317 (0x52A240)
INT_PTR CGObjChar::TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    CGObjChar* pAttacker = (CGObjChar*)nArg1;
    // The hit info was loaded into eax before the compare.
    if (pAttacker == this)
        return nArg5;
    if (GetLifeState() == 2)
        return 0;
    int nLast;
    BOOL bKilled = ApplyDamage(this, pAttacker, nArg2, (WORD)nArg4, (BYTE*)nArg5, &nLast);
    if (!bKilled)
        return nLast;

    if (!m_EventHandlers.IsEventBlocked(0, 2) && FireKillEvent(this, 0, pAttacker) == 3)
        return 3;
    if (IsMonster() && pAttacker && pAttacker->IsPC())
    {
        RaisePartyEvent(pAttacker, 4);
        if (GetMonsterClass() == 3 &&
            !GetSingleton_CGameWorldMgr()->CanReturnTo(m_WorldContext.m_wWorldID))
            RaiseEventToWorldUsers(54, 0, this);
    }
    if (IsPC() && pAttacker && pAttacker->IsPC())
        RaisePartyEvent(pAttacker, 53);
    DieDefault();
    if (!m_EventHandlers.IsEventBlocked(2, 2) && FireKillEvent(this, 2, pAttacker) == 3)
        return 3;
    int nMonster = IsMonster();
    if (!nMonster)
        return 0;
    if (!pAttacker)
        return nMonster;
    if (pAttacker->IsPC())
    {
        // The world event 0x10401: the world, the killer's JID, the game ID, the class.
        CGameEventArg arg;
        BYTE byClass = GetMonsterClass();
        DWORD dwJID = pAttacker->GetJID();
        DWORD dwGameID = m_dwGameID;
        GOBJ_POSITION pos;
        GetWorldID(&pos);
        arg.WriteDWORD(*(DWORD*)&pos);
        arg.WriteDWORD(dwJID);
        arg.WriteDWORD(dwGameID);
        arg.WriteBYTE(byClass);
        GetSingleton_CGameWorldMgr();
        GetWorldID(&pos);
        DWORD dwEvent = 0x10401;
        CGameWorldMgr::FireTriggerEvent(*(DWORD*)&pos, &dwEvent, &arg);
        RaisePartyEvent(pAttacker, 6);
    }
    return 0;
}

// CGObjChar::vf318 (0x52D460): no events; the fortress manager learns the hit and the kill.
int CGObjChar::TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    CGObjChar* pAttacker = (CGObjChar*)nArg1;
    int nDamage = nArg2;
    if (pAttacker == this || GetLifeState() == 2)
        return 0;
    int nLast;
    BOOL bKilled = ApplyDamage(this, pAttacker, nDamage, (WORD)nArg4, (BYTE*)nArg5, &nLast);
    GetSingleton_CSiegeFortressMgr();
    int nQuestType = CSiegeFortressMgr::GetSiegeQuestType(this);
    // eax: the type without an attacker, IsPC, the type, or after sub_6317D0 (void here) 0.
    nLast = nQuestType;
    if (pAttacker)
    {
        nLast = pAttacker->IsPC();
        if (nLast && nQuestType)
        {
            GetSingleton_CSiegeFortressMgr()->AddQuestDamage(pAttacker, this, nDamage);
            nLast = 0;
        }
    }
    if (!bKilled)
        return nLast;
    GOBJ_POSITION pos;
    CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
    GetWorldID(&pos);
    DWORD dwFortressID = pWorldMgr->OnLoginInSiegeWorld((WORD)*(DWORD*)&pos);
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning() && IsPC())
    {
        if (!pAttacker)
            return DieInSiege();
        if (pAttacker->IsPC())
            GetSingleton_CSiegeFortressMgr()->Sub635290(dwFortressID,
                                       pAttacker, this);
    }
    if (pAttacker && pAttacker->IsPC() && nQuestType)
        GetSingleton_CSiegeFortressMgr()->OnQuestKill(dwFortressID, pAttacker, this,
                                                      nQuestType);
    return DieInSiege();
}

// CGObjNPC::vf317 / vf318 (0x52A940 / 0x52D770): the damage map, then CGObjChar's with the
// owner of a COS as the attacker.
INT_PTR CGObjNPC::TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    CGObjChar* pAttacker = AddToDamageMap(this, (CGObjChar*)nArg1, nArg2);
    return CGObjChar::TakeDamageDefault((INT_PTR)pAttacker, nArg2, nArg3, nArg4, nArg5);
}

int CGObjNPC::TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    CGObjChar* pAttacker = AddToDamageMap(this, (CGObjChar*)nArg1, nArg2);
    return CGObjChar::TakeDamageInSiege((INT_PTR)pAttacker, nArg2, nArg3, nArg4, nArg5);
}

// CGObjMob::vf317 / vf318 (0x52A8E0 / 0x52D710): a hit thief or hunter monster lives 20 s more.
INT_PTR CGObjMob::TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    CGObjNPC::TakeDamageDefault(nArg1, nArg2, nArg3, nArg4, nArg5);
    int nResult = IsThiefMonster();
    if (!nResult)
        nResult = IsHunterMonster();
    if (nResult)
        m_dwLifeTime = 20000;
    return nResult;
}

int CGObjMob::TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    CGObjNPC::TakeDamageInSiege(nArg1, nArg2, nArg3, nArg4, nArg5);
    int nResult = IsThiefMonster();
    if (!nResult)
        nResult = IsHunterMonster();
    if (nResult)
        m_dwLifeTime = 20000;
    return nResult;
}

// CGObjCOS::vf317 / vf318 (0x52A1E0 / 0x52D400): the owner is attacked (by the owner of an
// attacking COS); the attacker stays itself when the COS has no owner.
INT_PTR CGObjCOS::TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    CGObjChar* pAttacker = (CGObjChar*)nArg1;
    if (pAttacker == this)
        return 0;
    if (pAttacker && m_pOwner)
    {
        if (pAttacker->IsCOS())
            pAttacker = COSOwnerOf(pAttacker);
        ((CGObjPC*)m_pOwner)->OnAttacked(pAttacker);
    }
    return CGObjNPC::TakeDamageDefault((INT_PTR)pAttacker, nArg2, nArg3, nArg4, nArg5);
}

int CGObjCOS::TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    CGObjChar* pAttacker = (CGObjChar*)nArg1;
    if (pAttacker == this)
        return 0;
    if (pAttacker && m_pOwner)
    {
        if (pAttacker->IsCOS())
            pAttacker = COSOwnerOf(pAttacker);
        ((CGObjPC*)m_pOwner)->OnAttacked(pAttacker);
    }
    return CGObjNPC::TakeDamageInSiege((INT_PTR)pAttacker, nArg2, nArg3, nArg4, nArg5);
}

// j_CGObjNPC::vf317 (0x52AA80): slot 317 of both siege classes jumps to CGObjNPC's.
INT_PTR CGObjSiegeObject::TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                                            INT_PTR nArg5)
{
    return CGObjNPC::TakeDamageDefault(nArg1, nArg2, nArg3, nArg4, nArg5);
}

int CGObjPC::TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5)
{
    CGObjChar* pAttacker = (CGObjChar*)nArg1;
    if (pAttacker == this)
        return 0;
    if (pAttacker)
    {
        if (pAttacker->IsCOS())
            pAttacker = ((CGObjCOS*)pAttacker)->m_pOwner;
        OnAttacked(pAttacker);
    }
    return CGObjChar::TakeDamageInSiege((INT_PTR)pAttacker, nArg2, nArg3, nArg4, nArg5);
}

// CGObjPC::vf394 (0x5293A0): a COS target is checked itself, then its owner. Players: not the
// own COS (0x3006), both in a PK region (0x3009 without a region, 0x3018), not a party member
// (0x3022), not in the map +0x2030 total 1 (0x3009); a damage tick, a hostile guild, the job
// enemies, the controller's slot 8 and the self-defence map +0x2030 allow the attack; then the
// teenage server (0x3025), the flags and the PK limits (level 20, the penalty points 200000, the
// daily PK 15). Monsters by the job state (traders and the PK state 3 spare the hunter
// monsters, hunters the thief monsters, state 4 both); siege objects and structures pass.
int CGObjPC::CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    CGObjChar* pTarget = (CGObjChar*)nArg1;
    WORD* pwError = (WORD*)nArg3;
    if (!pTarget)
        return Refuse(pwError, 0x3006);
    if (pTarget->IsCOS() == 1)
    {
        if (!CGObjChar::CheckAttackableDefault((INT_PTR)pTarget, nArg2, nArg3))
            return 0;
        pTarget = ((CGObjCOS*)pTarget)->m_pOwner;
    }
    if (!pTarget)
        return Refuse(pwError, 0x3006);
    if (!CGObjChar::CheckAttackableDefault((INT_PTR)pTarget, nArg2, nArg3))
        return 0;
    if (pTarget->IsPC() == 1)
    {
        CGObjPC* pPC = (CGObjPC*)pTarget;
        if (IsSelfOrOwnCOS(pTarget))
            return Refuse(pwError, 0x3006);
        if (!m_pRegion || !pTarget->m_pRegion)
            return Refuse(pwError, 0x3009);
        if (!m_pRegion->m_pRef->IsBattleField || !pTarget->m_pRegion->m_pRef->IsBattleField)
            return Refuse(pwError, 0x3018);
        if (m_pParty)
        {
            DWORD dwPartyID = static_cast<CGObjPC*>(pTarget)->GetPartyID();
            if (GetPartyID() == dwPartyID)
                return Refuse(pwError, 0x3022);
        }
        if (pPC->IsMap2030Total1())                                // sub_4F14D0
            return Refuse(pwError, 0x3009);
        if (CanDamageByAbnormal(pTarget, 0) == 1)          // sub_4EB320
            return 1;
        if (!CheckTraderAgainstHunter(pPC, this, pwError))
            return 0;
        if (CGObjPC::IsHostileGuild(pTarget, this) == 1)                  // sub_4EB390
            return 1;
        if (GetSingleton_CMainProcess()->m_ShardInfo.bTeenage)
            return Refuse(pwError, 0x3025);
        if (IsJobEnemyOf(pTarget))
            return 1;
        if ((nArg2 & 2) && m_pLifeState[0x0C] == 0 && pTarget->m_pLifeState[0x0C] == 1)
            return 0;
        if (CallController8((INT_PTR)pTarget))                 // sub_4EB590
        {
            if (m_dw2178 && IsJobEnemyOf(pTarget) == 1)
                return Refuse(pwError, 0x3019);
            return 1;
        }
        // The self-defence entry (0x4B3D50, named STL_tree_LowerBound_2, is a find).
        if (m_map2030.find(pTarget->m_dwGameID) != m_map2030.end())
            return 1;
        if (nArg2 & 1)
            return 0;
        if (GetLevel() < 20)
            return Refuse(pwError, 0x3016);
        if (pTarget->GetLevel() < 20)
            return Refuse(pwError, 0x3017);
        CInstancePC* pRecord = (CInstancePC*)m_pRecord;
        if (pRecord->PKPenaltyPoint >= 200000)
            return Refuse(pwError, 0x3015);
        if ((char)pRecord->DailyPK >= 15)
            return Refuse(pwError, 0x3014);
        return 1;
    }
    if (pTarget->IsNPCNPC())
        return Refuse(pwError, 0x3006);
    if (!pTarget->IsMonster())
    {
        if (pTarget->IsSiegeStruct() || pTarget->IsSiegeObject())
            return 1;
        return Refuse(pwError, 0x3006);
    }
    switch (GetJobState())
    {
    case 1:
    case 3:
        if (!pTarget->IsHunterMonster())
            return 1;
        return Refuse(pwError, 0x3006);
    case 2:
        if (!pTarget->IsThiefMonster())
            return 1;
        return Refuse(pwError, 0x3006);
    case 4:
        if (pTarget->IsThiefMonster() || pTarget->IsHunterMonster())
            return Refuse(pwError, 0x3006);
        return 1;
    default:
        return 1;
    }
}

// CGObjPC::vf395 (0x52BF90): outside a siege slot 394 (no siege structure or object, 0x3041).
// During a siege, in the fortress of the world: a structure takes only the basic attack of the
// weapon (0x3006); the owner guild and its alliance may not attack it (type 5 0x303E, a type 5
// of level 0 0x3044, type 3 in a state 0x3042, others 0x303F); the gate (type 1) only while the
// fortress allows (0x3040, 0x3046). Siege objects of the own guild / alliance 0x303C, type 2 by
// the basic attack, else in sight (0x3042). Players and COS of the own guild / alliance
// 0x303C, party members 0x3022, a COS in sight (0x3042, no owner too). Anything else: slot 394.
int CGObjPC::CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    CGObjChar* pTarget = (CGObjChar*)nArg1;
    WORD* pwError = (WORD*)nArg3;
    if (!GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        if (!pTarget->IsSiegeStruct() && !pTarget->IsSiegeObject())
            return CGObjPC::CheckAttackableDefault(nArg1, nArg2, nArg3);
        return Refuse(pwError, 0x3041);
    }
    CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
    CSiegeFortressMgr* pSiegeMgr = GetSingleton_CSiegeFortressMgr();
    GOBJ_POSITION pos;
    GetWorldID(&pos);
    DWORD dwFortressID = pWorldMgr->OnLoginInSiegeWorld((WORD)*(DWORD*)&pos);
    CSiegeFortress* pFortress = pSiegeMgr->FindFortress(dwFortressID);
    if (!pFortress)
        return 0;

    if (pTarget->IsSiegeStruct())
    {
        CGObjSiegeStruct* pStruct = (CGObjSiegeStruct*)pTarget;
        DWORD dwSkillID = m_SkillBlock.m_dwLastSkillID;
        if (m_SkillBlock.GetBasicAttackSkillID() != dwSkillID)
            return Refuse(pwError, 0x3006);
        if (pStruct->GetOwnerGuildID())
        {
            CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(pStruct->GetOwnerGuildID());
            if (!pGuild)
            {
                BSAssertFail();
                return Refuse(pwError, 0x3042);
            }
            if (pStruct->IsSiegeStructType5())
            {
                DWORD dwGuildID = pStruct->GetOwnerGuildID();
                if (dwGuildID == GetGuildID())
                    return Refuse(pwError, 0x303E);
                if (GetAllianceID())
                {
                    DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
                    if (GetAllianceID() == dwAllianceID)
                        return Refuse(pwError, 0x303E);
                }
                if (!pStruct->GetLevel())
                    return Refuse(pwError, 0x3044);
            }
            else if (pStruct->IsSiegeStructType3())
            {
                if (pStruct->GetState())
                    return Refuse(pwError, 0x3042);
            }
            else
            {
                DWORD dwGuildID = pStruct->GetOwnerGuildID();
                if (dwGuildID == GetGuildID())
                    return Refuse(pwError, 0x303F);
                if (GetAllianceID())
                {
                    DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
                    if (GetAllianceID() == dwAllianceID)
                        return Refuse(pwError, 0x303F);
                }
            }
        }
        if (pStruct->IsSiegeStructType1())
        {
            if (pFortress->GetDword0C())
                return Refuse(pwError, 0x3040);
            GetWorldID(&pos);
            if (!GetSingleton_CGameWorldMgr()->Sub5F89E0(*(DWORD*)&pos))
                return Refuse(pwError, 0x3046);
        }
        return 1;
    }

    if (pTarget->IsSiegeObject())
    {
        CGObjSiegeObject* pObject = (CGObjSiegeObject*)pTarget;
        if (pObject->GetOwnerGuildID())
        {
            CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(pObject->GetOwnerGuildID());
            if (!pGuild)
            {
                BSAssertFail();
                return Refuse(pwError, 0x3042);
            }
            DWORD dwGuildID = pObject->GetOwnerGuildID();
            if (dwGuildID == GetGuildID())
                return Refuse(pwError, 0x303C);
            if (GetAllianceID())
            {
                DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
                if (GetAllianceID() == dwAllianceID)
                    return Refuse(pwError, 0x303C);
            }
        }
        if (pObject->IsSiegeObjectType2())
        {
            DWORD dwSkillID = m_SkillBlock.m_dwLastSkillID;
            if (m_SkillBlock.GetBasicAttackSkillID() == dwSkillID)
                return 1;
            return Refuse(pwError, 0x3006);
        }
        if (g_pRegionManager->CanSee((GOBJ_PLACE*)&m_WorldContext.m_dw08,
                                     (GOBJ_PLACE*)&pTarget->m_WorldContext.m_dw08, 1))
            return 1;
        return Refuse(pwError, 0x3042);
    }

    if (pTarget->IsPC())
    {
        if (IsSafeBodyMode(pTarget))
            return Refuse(pwError, 0x3020);
        if (GetAllianceID())
        {
            DWORD dwAllianceID = ((CGObjPC*)pTarget)->GetAllianceID();
            if (GetAllianceID() == dwAllianceID)
                return Refuse(pwError, 0x303C);
        }
        DWORD dwGuildID = ((CGObjPC*)pTarget)->GetGuildID();
        if (GetGuildID() == dwGuildID)
            return Refuse(pwError, 0x303C);
        if (m_pParty)
        {
            DWORD dwPartyID = static_cast<CGObjPC*>(pTarget)->GetPartyID();
            if (GetPartyID() == dwPartyID)
                return Refuse(pwError, 0x3022);
        }
        return 1;
    }

    if (pTarget->IsCOS())
    {
        CGObjPC* pOwner = (CGObjPC*)((CGObjCOS*)pTarget)->m_pOwner;
        if (!pOwner)
            return Refuse(pwError, 0x3042);
        DWORD dwGuildID = pOwner->GetGuildID();
        if (dwGuildID == GetGuildID())
            return Refuse(pwError, 0x303C);
        if (GetAllianceID())
        {
            DWORD dwAllianceID = pOwner->GetAllianceID();
            if (GetAllianceID() == dwAllianceID)
                return Refuse(pwError, 0x303C);
        }
        if (!g_pRegionManager->CanSee((GOBJ_PLACE*)&m_WorldContext.m_dw08,
                                      (GOBJ_PLACE*)&pTarget->m_WorldContext.m_dw08, 1))
            return Refuse(pwError, 0x3042);
        return 1;
    }
    return CGObjPC::CheckAttackableDefault(nArg1, nArg2, nArg3);
}

// ---------------------------------------------------------------------------------------------
// The new check slots of the player (401 .. 411). The targets are CGObjChar*, the WORD error
// out where there is one.

// CGObjPC::vf401 (0x529770, slot 402 0x52CA40 jumps to it): a player target must be in the job
// state 4 exactly when this player is (0x3027).
int CGObjPC::vf401(DWORD_PTR dwArg1, DWORD_PTR dwArg2)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    WORD* pwError = (WORD*)dwArg2;
    *pwError = 0;
    if (!pTarget)
        return Refuse(pwError, 0x3006);
    if (pTarget->IsPC() == 1)
    {
        BOOL bJob = GetJobState() == 4;
        if (bJob != (pTarget->GetJobState() == 4))
            return Refuse(pwError, 0x3027);
    }
    return 1;
}

int CGObjPC::vf402(DWORD dwArg1, DWORD dwArg2)
{
    return CGObjPC::vf401(dwArg1, dwArg2);
}

// CGObjPC::vf403 (0x52B6D0): both of level 20 and not the own COS; a monster, an attacker of
// the player (map +0x2030), a murderer (byte 0x0C 2), a job enemy or a member of a hostile
// guild.
int CGObjPC::vf403(DWORD_PTR dwArg1)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    if (GetLevel() >= 20 && pTarget->GetLevel() >= 20 && !IsSelfOrOwnCOS(pTarget))
    {
        if (pTarget->IsMonster())
            return 1;
        if (((CGObjPC*)pTarget)->m_map2030.size())
            return 1;
        if (pTarget->m_pLifeState[0x0C] == 2)
            return 1;
        if (IsJobEnemyOf(pTarget))
            return 1;
        if (m_pGuildMember &&
            ((CGuildCommon*)m_pGuildMember)->IsHostileGuild(
                ((CGObjPC*)pTarget)->GetGuildID()) == 1)
            return 1;
    }
    return 0;
}

INT_PTR CGObjSiegeStruct::TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                                            INT_PTR nArg5)
{
    return CGObjNPC::TakeDamageDefault(nArg1, nArg2, nArg3, nArg4, nArg5);
}

// CGObjSiegeObject::vf318 (0x52D8B0): an object of type 2 takes from a player only the basic
// attack of the weapon.
int CGObjSiegeObject::TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                                        INT_PTR nArg5)
{
    CGObjChar* pAttacker = (CGObjChar*)nArg1;
    if (pAttacker && pAttacker->IsPC() && IsSiegeObjectType2())
    {
        DWORD dwSkillID = pAttacker->GetCurSkillID();
        DWORD dwBasicID = pAttacker->m_SkillBlock.GetBasicAttackSkillID();
        if (dwBasicID != dwSkillID)
            return dwBasicID;
    }
    return CGObjNPC::TakeDamageInSiege(nArg1, nArg2, nArg3, nArg4, nArg5);
}

// CGObjSiegeStruct::vf318 (0x52D920): only the basic attack of a player hurts a structure; a
// structure of type 1 tells the fortress.
int CGObjSiegeStruct::TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                                        INT_PTR nArg5)
{
    CGObjChar* pAttacker = (CGObjChar*)nArg1;
    if (!pAttacker || !pAttacker->IsPC())      // a damage tick whose caster is gone
        return 0;
    DWORD dwSkillID = pAttacker->GetCurSkillID();
    DWORD dwBasicID = pAttacker->m_SkillBlock.GetBasicAttackSkillID();
    if (dwBasicID != dwSkillID)
        return dwBasicID;
    CGObjNPC::TakeDamageInSiege(nArg1, nArg2, nArg3, nArg4, nArg5);
    if (IsSiegeStructType1())
    {
        CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
        pMgr->Sub6352C0(GetFortressID(), pAttacker, nArg2);
    }
    // IsSiegeStructType1's 0, or after sub_6352C0 (void here) 0.
    return 0;
}

// CGObjChar::vf356 (0x5299E0, also NPCs and players): not a silk pet, not in a safe body mode
// (2 .. 4); body modes 6 / 7 only for a monster whose AI takes them; not the caster of status 9
// on the character, and the forced target when there is one.
int CGObjChar::IsEnemyDefault(DWORD_PTR dwArg1)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    if (!pTarget || pTarget->IsSilkPet() == 1)
        return 0;
    BYTE byMode = pTarget->GetBodyMode();
    if (byMode >= 2 && byMode <= 4)
        return 0;
    if (byMode == 7 || byMode == 6)
    {
        if (IsMonster() == 1)
        {
            if (!m_pCmdSource)
            {
                BSAssertFail();
                return 0;
            }
            if (m_pCmdSource->GetAIFlags() & 0x200)
                return 1;
        }
        return 0;
    }
    if (!(m_AbnormalStatus.m_dwMask & 0x200) || !m_AbnormalStatus.m_aStatus[9].byActive ||
        pTarget->m_dwGameID != m_AbnormalStatus.m_aStatus[9].dwCasterID)
    {
        const Skill::sSkillActor* pForced = m_SkillBlock.m_pHitmBuff;
        if (!pForced || pForced->pData->dwCasterID == pTarget->m_dwGameID)
            return 1;
    }
    return 0;
}

// CGObjChar::vf357 (0x52CAB0): a jump to slot 356's body.
int CGObjChar::IsEnemyInSiege(DWORD_PTR dwArg1)
{
    return CGObjChar::IsEnemyDefault(dwArg1);
}

// CGObjMob::vf356 (0x5298C0): no player of slot 360 and no mercenary; with the filter on, a
// monster of type 1 spares the modified characters (+0x1C84 .. +0x1C8C; a COS for its owner)
// by its rarity class: 0 bit 0, 1 bit 1, 3 bit 2, 6 bit 3, while its level is not above the
// highest modifier.
int CGObjMob::IsEnemyDefault(DWORD_PTR dwArg1)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    if (!CGObjChar::IsEnemyDefault(dwArg1) ||
        (pTarget->IsPC() && pTarget->m_SkillBlock.m_pStoneBuff) || pTarget->IsMercenary() == 1)
        return 0;
    if (m_byAllowFilter)
    {
        CGObjChar* pChar = pTarget;
        if (pTarget->IsNPC() && pTarget->IsCOS())
            pChar = COSOwnerOf(pTarget);
        if (IsMonsterType1() && pChar && pChar->m_bModified)
        {
            DWORD dwMask = pChar->m_dwModifierMask;
            DWORD dwMax = pChar->m_dwModifierMax;
            BOOL bClear;
            switch (m_byRarity & 0xF)
            {
            case 0:
                return !(dwMask & 1) || GetLevel() > dwMax;
            case 1:
                bClear = !(dwMask & 2);
                break;
            case 3:
                bClear = !(dwMask & 4);
                break;
            case 6:
                bClear = !(dwMask & 8);
                break;
            default:
                return 1;
            }
            if (!bClear && GetLevel() <= dwMax)
                return 0;
        }
    }
    return 1;
}

// CGObjMob::vf357 (0x52CA70): no siege structure and no siege object of type 2.
int CGObjMob::IsEnemyInSiege(DWORD_PTR dwArg1)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    return pTarget->IsSiegeStruct() != 1 && pTarget->IsSiegeObjectType2() != 1 &&
           CGObjMob::IsEnemyDefault(dwArg1);
}

// CGObjCOS::vf356 (0x529AE0): not the owner.
int CGObjCOS::IsEnemyDefault(DWORD_PTR dwArg1)
{
    int nResult = CGObjChar::IsEnemyDefault(dwArg1);
    if (nResult)
        return m_pOwner != (CGObjChar*)dwArg1;
    return nResult;
}

// CGObjCOS::vf357 (0x52CAD0): slot 356's body; NULL is asserted.
int CGObjCOS::IsEnemyInSiege(DWORD_PTR dwArg1)
{
    if (dwArg1)
        return CGObjCOS::IsEnemyDefault(dwArg1);
    BSAssertFail();
    return 0;
}

// CGObjCOS_Mercenary::vf356 / vf357 (0x529AA0 / 0x52CAC0): no mercenary whose command source is
// of kind 9.
int CGObjCOS_Mercenary::IsEnemyDefault(DWORD_PTR dwArg1)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    return CGObjCOS::IsEnemyDefault(dwArg1) &&
           (pTarget->IsMercenary() != 1 || pTarget->m_pCmdSource->GetKind() != 9);
}

int CGObjCOS_Mercenary::IsEnemyInSiege(DWORD_PTR dwArg1)
{
    return CGObjCOS_Mercenary::IsEnemyDefault(dwArg1);
}

// CGObjSiegeStruct::vf357 (0x52CD50): only during a siege, no siege object or structure.
int CGObjSiegeStruct::IsEnemyInSiege(DWORD_PTR dwArg1)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    if (!GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
        return 0;
    if (pTarget->IsSiegeObject() || pTarget->IsSiegeStruct())
        return 0;
    return CGObjChar::IsEnemyDefault(dwArg1) != 0;
}

// CGObjSiegeObject::vf357 (0x52CAF0): the members of the owner guild and of its alliance are
// friends. During a siege: players, COS (for the owner) and the siege objects of other guilds;
// outside: only players of a hostile guild or in the murderer state (byte 0x0C 2).
int CGObjSiegeObject::IsEnemyInSiege(DWORD_PTR dwArg1)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        if (!CGObjChar::IsEnemyDefault(dwArg1))
            return 0;
        GetSingleton_CGuildManager();
        CGuild* pGuild = FindOwnerGuild(GetOwnerGuildID());
        if (!pGuild)
        {
            BSAssertFail();
            return 0;
        }
        if (pTarget->IsPC())
        {
            DWORD dwGuildID = ((CGuildCommon*)pGuild)->GetID();
            if (dwGuildID == ((CGObjPC*)pTarget)->GetGuildID())
                return 0;
            if (!pGuild->GetAllianceIDChecked())
                return 1;
            DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
            return ((CGObjPC*)pTarget)->GetAllianceID() != dwAllianceID;
        }
        if (pTarget->IsCOS())
        {
            CGObjPC* pOwner = (CGObjPC*)COSOwnerOf(pTarget);
            DWORD dwGuildID = pOwner->GetGuildID();
            if (((CGuildCommon*)pGuild)->GetID() == dwGuildID)
                return 0;
            if (!pGuild->GetAllianceIDChecked())
                return 1;
            DWORD dwAllianceID = pOwner->GetAllianceID();
            return dwAllianceID != pGuild->GetAllianceIDChecked();
        }
        if (pTarget->IsSiegeObject())
        {
            CGObjSiegeObject* pObject = (CGObjSiegeObject*)pTarget;
            DWORD dwGuildID = pObject->GetOwnerGuildID();
            if (((CGuildCommon*)pGuild)->GetID() == dwGuildID)
                return 0;
            CGuild* pOtherGuild = FindOwnerGuild(pObject->GetOwnerGuildID());
            if (!pOtherGuild)
                return 0;
            if (!pGuild->GetAllianceIDChecked())
                return 1;
            DWORD dwAllianceID = pOtherGuild->GetAllianceIDChecked();
            return pGuild->GetAllianceIDChecked() != dwAllianceID;
        }
        return 1;
    }
    if (!GetOwnerGuildID())
        return 0;
    GetSingleton_CGuildManager();
    CGuild* pGuild = FindOwnerGuild(GetOwnerGuildID());
    if (!pGuild)
    {
        BSAssertFail();
        return 0;
    }
    if (!pTarget->IsPC())
        return 0;
    DWORD dwGuildID = ((CGuildCommon*)pGuild)->GetID();
    if (dwGuildID == ((CGObjPC*)pTarget)->GetGuildID())
        return 0;
    if (pGuild->GetAllianceIDChecked())
    {
        DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
        if (((CGObjPC*)pTarget)->GetAllianceID() == dwAllianceID)
            return 0;
    }
    if (pTarget->m_pLifeState[0x0C] == 2)
        return 1;
    return ((CGuildCommon*)pGuild)->IsHostileGuild(((CGObjPC*)pTarget)->GetGuildID()) == 1;
}

// ---------------------------------------------------------------------------------------------
// The attack check slots (394 default, 395 siege, 396 battle arena): may the character attack
// the target. nArg1 the target, nArg2 the flags (bit 0: no PK, bit 1: no murder), nArg3 the
// WORD error out (GObjCombat.h).

// The body mode test of the checks: either side in a safe body mode (the character 2, the
// target 2 .. 4).
BOOL CGObjChar::IsSafeBodyMode(CGObjChar* pTarget)
{
    return GetBodyMode() == 2 || pTarget->GetBodyMode() == 2 ||
           pTarget->GetBodyMode() == 3 || pTarget->GetBodyMode() == 4;
}

BOOL TypeID_Is1_2_3_7(const WORD* pwTypeID)
{
    return RefTypeID_Is(*pwTypeID, 1, 1, 2, 3, 7);
}

// CGObjChar::vf394 (0x5291D0, also NPCs): no skill object, silk pet or COS 1-2-3-7, no safe body
// mode; a target of body mode 6 / 7 only when its skill block allows the character; two
// players of one free battle team (5: none) are friends; a COS in a safe body mode of its owner
// is refused.
int CGObjChar::CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    CGObjChar* pTarget = (CGObjChar*)nArg1;
    WORD* pwError = (WORD*)nArg3;
    *pwError = 0;
    if (!pTarget || pTarget == this || pTarget->IsSkillObject() || pTarget->IsSilkPet())
        return Refuse(pwError, 0x3006);
    WORD wTypeID;
    if (TypeID_Is1_2_3_7(pTarget->GetTID(&wTypeID)))
        return Refuse(pwError, 0x3006);
    if (IsSafeBodyMode(pTarget))
        return Refuse(pwError, 0x3020);
    if (pTarget->GetBodyMode() == 7 || pTarget->GetBodyMode() == 6)
    {
        // The test of the skill block's address (a pointer adjustment of the original).
        CGCharSkillBlock* pBlock = &pTarget->m_SkillBlock;
        if (!pBlock)
            return Refuse(pwError, 0x3009);
        if (!pBlock->IsIncompatibleWith(this))                          // sub_59E130
            return Refuse(pwError, 0x3006);
    }
    if (pTarget->IsPC() && IsPC() && ((CGObjPC*)this)->IsInFreeBattleTeam())
    {
        BYTE byTeam = ((CGObjPC*)this)->m_byFreeBattleTeam;
        if (byTeam != 5 && byTeam == ((CGObjPC*)pTarget)->m_byFreeBattleTeam)
            return Refuse(pwError, 0x3020);
    }
    if (pTarget->IsCOS())
    {
        CGObjChar* pOwner = COSOwnerOf(pTarget);
        if (pOwner)
        {
            BYTE byMode = pOwner->GetBodyMode();
            if (byMode == 2 || byMode == 3 || byMode == 4)
                return Refuse(pwError, 0x3020);
            // The target is a COS here, so its IsPC is never TRUE (and the team test is the
            // opposite of the one above).
            if (pOwner->IsPC() && pTarget->IsPC() && ((CGObjPC*)pOwner)->IsInFreeBattleTeam())
            {
                BYTE byTeam = ((CGObjPC*)pOwner)->m_byFreeBattleTeam;
                if (byTeam != 5 && byTeam != ((CGObjPC*)pTarget)->m_byFreeBattleTeam)
                    return Refuse(pwError, 0x3020);
            }
        }
    }
    return 1;
}

// CGObjChar::vf395 (0x52BF80): a jump to slot 394's body.
int CGObjChar::CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    return CGObjChar::CheckAttackableDefault(nArg1, nArg2, nArg3);
}

// CGObjChar::vf396 (0x528D70, every class): in an arena world (sub_667700), in sight (0x3010),
// no NPC NPC, and the two are enemies in the arena.
int CGObjChar::CheckAttackableInBattleArena(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    CGObjChar* pTarget = (CGObjChar*)nArg1;
    WORD* pwError = (WORD*)nArg3;
    if (!pTarget)
        return Refuse(pwError, 0x3006);
    CBattleArenaManager* pMgr = GetSingleton_CBattleArenaManager();
    GOBJ_POSITION pos;
    if (!pMgr->IsArenaInPlay((const DWORD*)pTarget->GetWorldID(&pos)))
        return Refuse(pwError, 0x3006);
    if (IsSafeBodyMode(pTarget))
        return Refuse(pwError, 0x3020);
    if (!g_pRegionManager->CanSee((GOBJ_PLACE*)&m_WorldContext.m_dw08,
                                  (GOBJ_PLACE*)&pTarget->m_WorldContext.m_dw08, 0))
        return Refuse(pwError, 0x3010);
    if (pTarget->IsNPCNPC())
        return Refuse(pwError, 0x3006);
    if (GetSingleton_CBattleArenaManager()->AreEnemies(pTarget, this))
        return 1;
    return Refuse(pwError, 0x3006);
}

// CGObjMob::vf394 (0x529110): no player of slot 360, a hunter monster spares traders, a thief
// monster thieves; a monster attacks a monster only when one of them is under status 16.
int CGObjMob::CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    CGObjChar* pTarget = (CGObjChar*)nArg1;
    if (!CGObjChar::CheckAttackableDefault(nArg1, nArg2, nArg3) ||
        (pTarget->IsPC() && pTarget->m_SkillBlock.m_pStoneBuff) ||
        (IsHunterMonster() == 1 && pTarget->IsTraderSideJob() == 1) ||
        (IsThiefMonster() == 1 && pTarget->IsThiefSideJob() == 1))
        return 0;
    if (!(m_AbnormalStatus.m_dwMask & 0x10000) && pTarget->IsMonster() &&
        !(pTarget->m_AbnormalStatus.m_dwMask & 0x10000))
        return Refuse((WORD*)nArg3, 0x3006);
    return 1;
}

// CGObjMob::vf395 (0x52BF20): no siege structure and no siege object of type 2.
int CGObjMob::CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    CGObjChar* pTarget = (CGObjChar*)nArg1;
    if (pTarget->IsSiegeStruct() != 1 && pTarget->IsSiegeObjectType2() != 1)
        return CGObjMob::CheckAttackableDefault(nArg1, nArg2, nArg3);
    return Refuse((WORD*)nArg3, 0x3006);
}

// CGObjCOS::vf394 (0x528F40): the owner's check (slot 394); a refusal goes to the command source
// (event 19) and a gold pet tells its owner (0xB0C5 {2, 2, 0x3009, game ID}).
int CGObjCOS::CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    CGObjChar* pTarget = (CGObjChar*)nArg1;
    WORD* pwError = (WORD*)nArg3;
    if (!m_pOwner || !pTarget)
        return Refuse(pwError, 0x3006);
    if (IsSafeBodyMode(pTarget))
        return Refuse(pwError, 0x3020);
    BYTE byTeam = ((CGObjPC*)m_pOwner)->m_byFreeBattleTeam;
    if (pTarget->IsPC() && m_pOwner->IsPC() && ((CGObjPC*)m_pOwner)->IsInFreeBattleTeam() &&
        byTeam != 5 && byTeam == ((CGObjPC*)pTarget)->m_byFreeBattleTeam)
        return Refuse(pwError, 0x3020);
    if (m_pOwner->CheckAttackableDefault(nArg1, nArg2, nArg3))
        return 1;
    if (m_pCmdSource)
        m_pCmdSource->OnEvent(19, (DWORD_PTR)pTarget, *pwError);
    if (IsGoldPet())
    {
        CMsg* pMsg = m_pOwner->AllocMsgForPeer(0xB0C5);
        BYTE byResult = 2;
        BYTE byKind = 2;
        WORD wError = 0x3009;
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&wError, 2);
        pMsg->WriteBytes(&m_dwGameID, 4);
        m_pOwner->SendMsgToPeer(pMsg);
    }
    return 0;
}

// CGObjCOS::vf395 (0x52BDC0): a player or COS target must be in sight, then the owner's slot
// 395; no siege structure otherwise (0x3045).
int CGObjCOS::CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    CGObjChar* pTarget = (CGObjChar*)nArg1;
    WORD* pwError = (WORD*)nArg3;
    if (!m_pOwner || !pTarget)
        return Refuse(pwError, 0x3006);
    if (IsSafeBodyMode(pTarget))
        return Refuse(pwError, 0x3020);
    if (!pTarget->IsPC() && !pTarget->IsCOS())
    {
        if (pTarget->IsSiegeStruct())
            return Refuse(pwError, 0x3045);
    }
    else if (!g_pRegionManager->CanSee((GOBJ_PLACE*)&m_WorldContext.m_dw08,
                                       (GOBJ_PLACE*)&pTarget->m_WorldContext.m_dw08, 1))
    {
        // BUG(GS-894): out of sight is refused without an error code (*pwError is left).
        if (m_pCmdSource)
            m_pCmdSource->OnEvent(19, (DWORD_PTR)pTarget, *pwError);
        return 0;
    }
    if (m_pOwner->CheckAttackableInSiege(nArg1, nArg2, nArg3))
        return 1;
    if (m_pCmdSource)
        m_pCmdSource->OnEvent(19, (DWORD_PTR)pTarget, *pwError);
    return 0;
}

// CGObjSiegeStruct::vf395 (0x52C500): only during a siege (0x3043); a structure without an owner
// guild may be attacked by anyone; the owner guild, its alliance and their COS may not (0x303C).
int CGObjSiegeStruct::CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    CGObjChar* pTarget = (CGObjChar*)nArg1;
    WORD* pwError = (WORD*)nArg3;
    if (!GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
        return Refuse(pwError, 0x3043);
    if (!GetOwnerGuildID())
        return 1;
    GetSingleton_CGuildManager();
    CGuild* pGuild = FindOwnerGuild(GetOwnerGuildID());
    if (!pGuild)
    {
        BSAssertFail();
        return Refuse(pwError, 0x3042);
    }
    if (pTarget->IsPC())
    {
        if (IsSafeBodyMode(pTarget))
            return Refuse(pwError, 0x3020);
        DWORD dwGuildID = GetOwnerGuildID();
        if (((CGObjPC*)pTarget)->GetGuildID() == dwGuildID)
            return Refuse(pwError, 0x303C);
        if (!((CGObjPC*)pTarget)->GetAllianceID())
            return 1;
        DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
        if (((CGObjPC*)pTarget)->GetAllianceID() == dwAllianceID)
            return Refuse(pwError, 0x303C);
        return 1;
    }
    if (pTarget->IsCOS())
    {
        CGObjPC* pOwner = (CGObjPC*)COSOwnerOf(pTarget);
        DWORD dwGuildID = GetOwnerGuildID();
        if (pOwner->GetGuildID() == dwGuildID)
            return Refuse(pwError, 0x303C);
        if (!pOwner->GetAllianceID())
            return 1;
        DWORD dwAllianceID = pOwner->GetAllianceID();
        if (dwAllianceID == pGuild->GetAllianceIDChecked())
            return Refuse(pwError, 0x303C);
        return 1;
    }
    return 1;
}

// CGObjSiegeObject::vf395 (0x52C6A0): during a siege the owner guild and its alliance (and their
// COS / siege objects) are friends, players and COS must be in sight unless the object is of
// type 2, and siege structures are refused (0x3042). Outside a siege only players of a hostile
// guild or in the murderer state; *pwError is 0x3042 on those paths, also when they succeed.
int CGObjSiegeObject::CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3)
{
    CGObjChar* pTarget = (CGObjChar*)nArg1;
    WORD* pwError = (WORD*)nArg3;
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        if (!GetOwnerGuildID())
            return 1;
        GetSingleton_CGuildManager();
        CGuild* pGuild = FindOwnerGuild(GetOwnerGuildID());
        if (!pGuild)
        {
            BSAssertFail();
            return Refuse(pwError, 0x3042);
        }
        if (pTarget->IsPC())
        {
            if (IsSafeBodyMode(pTarget))
                return Refuse(pwError, 0x3020);
            if (!IsSiegeObjectType2() &&
                !g_pRegionManager->CanSee((GOBJ_PLACE*)&m_WorldContext.m_dw08,
                                          (GOBJ_PLACE*)&pTarget->m_WorldContext.m_dw08, 1))
                return Refuse(pwError, 0x3042);
            DWORD dwGuildID = ((CGuildCommon*)pGuild)->GetID();
            if (dwGuildID == ((CGObjPC*)pTarget)->GetGuildID())
                return Refuse(pwError, 0x303C);
            if (!pGuild->GetAllianceIDChecked())
                return 1;
            DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
            if (((CGObjPC*)pTarget)->GetAllianceID() != dwAllianceID)
                return 1;
            return Refuse(pwError, 0x303C);
        }
        if (pTarget->IsCOS())
        {
            if (!IsSiegeObjectType2() &&
                !g_pRegionManager->CanSee((GOBJ_PLACE*)&m_WorldContext.m_dw08,
                                          (GOBJ_PLACE*)&pTarget->m_WorldContext.m_dw08, 1))
                return Refuse(pwError, 0x3042);
            CGObjPC* pOwner = (CGObjPC*)COSOwnerOf(pTarget);
            DWORD dwGuildID = pOwner->GetGuildID();
            if (((CGuildCommon*)pGuild)->GetID() == dwGuildID)
                return Refuse(pwError, 0x303C);
            if (!pGuild->GetAllianceIDChecked())
                return 1;
            DWORD dwAllianceID = pOwner->GetAllianceID();
            if (dwAllianceID != pGuild->GetAllianceIDChecked())
                return 1;
            return Refuse(pwError, 0x303C);
        }
        if (pTarget->IsSiegeObject())
        {
            CGObjSiegeObject* pObject = (CGObjSiegeObject*)pTarget;
            if (pObject->IsSiegeObjectType2())
                return Refuse(pwError, 0x3042);
            DWORD dwGuildID = pObject->GetOwnerGuildID();
            if (((CGuildCommon*)pGuild)->GetID() == dwGuildID)
                return Refuse(pwError, 0x303C);
            CGuild* pOtherGuild = FindOwnerGuild(pObject->GetOwnerGuildID());
            if (!pOtherGuild)
            {
                BSAssertFail();
                return Refuse(pwError, 0x3042);
            }
            if (!pGuild->GetAllianceIDChecked())
                return 1;
            DWORD dwAllianceID = pOtherGuild->GetAllianceIDChecked();
            if (pGuild->GetAllianceIDChecked() != dwAllianceID)
                return 1;
            return Refuse(pwError, 0x303C);
        }
        if (pTarget->IsSiegeStruct())
            return Refuse(pwError, 0x3042);
        return 1;
    }
    if (!GetOwnerGuildID())
        return Refuse(pwError, 0x3043);
    GetSingleton_CGuildManager();
    CGuild* pGuild = FindOwnerGuild(GetOwnerGuildID());
    if (!pGuild)
    {
        BSAssertFail();
        return Refuse(pwError, 0x3042);
    }
    if (!pTarget->IsPC())
        return Refuse(pwError, 0x3043);
    *pwError = 0x3042;
    DWORD dwGuildID = ((CGuildCommon*)pGuild)->GetID();
    if (dwGuildID == ((CGObjPC*)pTarget)->GetGuildID())
        return 0;
    if (pGuild->GetAllianceIDChecked())
    {
        DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
        if (((CGObjPC*)pTarget)->GetAllianceID() == dwAllianceID)
            return 0;
    }
    if (pTarget->m_pLifeState[0x0C] == 2)
        return 1;
    if (((CGuildCommon*)pGuild)->IsHostileGuild(((CGObjPC*)pTarget)->GetGuildID()) == 1)
        return 1;
    return Refuse(pwError, 0x3043);
}

// CGObjPC::vf404 (0x52DA50): not the own COS; a monster, an attacker of the player or a
// murderer; else not of the alliance or the guild, and only during a siege.
int CGObjPC::vf404(DWORD_PTR dwArg1)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    if (IsSelfOrOwnCOS(pTarget))
        return 0;
    if (pTarget->IsMonster() || ((CGObjPC*)pTarget)->m_map2030.size() ||
        pTarget->m_pLifeState[0x0C] == 2)
        return 1;
    if (GetAllianceID())
    {
        DWORD dwAllianceID = ((CGObjPC*)pTarget)->GetAllianceID();
        if (GetAllianceID() == dwAllianceID)
            return 0;
    }
    DWORD dwGuildID = ((CGObjPC*)pTarget)->GetGuildID();
    if (GetGuildID() == dwGuildID)
        return 0;
    return GetSingleton_CSiegeFortressMgr()->IsSiegeRunning();
}

// CGObjPC::vf405 (0x52BC10): not the own COS, a flag world running; a monster, or the two are
// enemies in the flag world.
int CGObjPC::vf405(DWORD_PTR dwArg1)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    if (IsSelfOrOwnCOS(pTarget))
        return 0;
    if (!GetSingleton_CFlagWorldManager()->GetState())
        return 0;
    if (pTarget->IsMonster())
        return 1;
    return GetSingleton_CFlagWorldManager()->Sub646160(pTarget, this);
}

// CGObjPC::vf406 (0x52BC90): the flag world attack check (0x3006, 0x3020).
int CGObjPC::vf406(DWORD_PTR dwArg1, DWORD dwArg2, DWORD_PTR dwArg3)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    WORD* pwError = (WORD*)dwArg3;
    if (!pTarget)
        return Refuse(pwError, 0x3006);
    if (!GetSingleton_CFlagWorldManager()->GetState())
        return 0;
    if (IsSafeBodyMode(pTarget))
        return Refuse(pwError, 0x3020);
    if (pTarget->IsMonster())
        return 1;
    if (pTarget->IsNPCNPC())
        return Refuse(pwError, 0x3006);
    return GetSingleton_CFlagWorldManager()->Sub646160(pTarget, this);
}

// CGObjPC::vf407 (0x52BD70): not enemies in the flag world, then slot 401.
int CGObjPC::vf407(DWORD_PTR dwArg1, DWORD dwArg2)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    if (!pTarget)
        return 0;
    if (GetSingleton_CFlagWorldManager()->Sub646160(pTarget, this))
        return 0;
    return vf401(dwArg1, dwArg2);
}

// CGObjPC::vf409 (0x528F30, slot 413 too, __stdcall): 0x18A2.
int CGObjPC::vf409(DWORD dwArg1, DWORD_PTR dwArg2)
{
    return Refuse((WORD*)dwArg2, 0x18A2);
}

int CGObjPC::vf413(DWORD dwArg1, DWORD_PTR dwArg2)
{
    return Refuse((WORD*)dwArg2, 0x18A2);
}

// CGObjPC::vf410 (0x528CF0): not the own COS, in an arena world (sub_6676C0); a monster, or the
// two are enemies in the arena.
int CGObjPC::vf410(DWORD_PTR dwArg1)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    if (!pTarget || IsSelfOrOwnCOS(pTarget))
        return 0;
    CBattleArenaManager* pMgr = GetSingleton_CBattleArenaManager();
    GOBJ_POSITION pos;
    if (!pMgr->IsArenaSlotTimeOver((const DWORD*)pTarget->GetWorldID(&pos)))
        return 0;
    if (pTarget->IsMonster())
        return 1;
    return GetSingleton_CBattleArenaManager()->AreEnemies(pTarget, this) != 0;
}

// CGObjPC::vf411 (0x528E90): in an arena world (sub_667700), not enemies in the arena (0x3006),
// then slot 401.
int CGObjPC::vf411(DWORD_PTR dwArg1, DWORD_PTR dwArg2)
{
    CGObjChar* pTarget = (CGObjChar*)dwArg1;
    WORD* pwError = (WORD*)dwArg2;
    if (!pTarget)
        return Refuse(pwError, 0x3006);
    CBattleArenaManager* pMgr = GetSingleton_CBattleArenaManager();
    GOBJ_POSITION pos;
    if (!pMgr->IsArenaInPlay((const DWORD*)pTarget->GetWorldID(&pos)))
        return Refuse(pwError, 0x3006);
    if (GetSingleton_CBattleArenaManager()->AreEnemies(pTarget, this))
        return Refuse(pwError, 0x3006);
    return vf401(dwArg1, dwArg2);
}

// ---------------------------------------------------------------------------------------------
// The job mode checks of the siege world context controller and the trijob part

BOOL CGObjPC::CanEnterJobMode(BYTE byJob, WORD* pwError)
{
    if (byJob == 4)
    {
        *pwError = 1;
        return 0;
    }
    if (m_Trijob.GetJobType() != byJob)                   // sub_60E040
        return Refuse(pwError, 0x189E);
    int nLength = lstrlenA(GetNickName());
    if (!nLength)
    {
        *pwError = 0x189F;
        return nLength;
    }
    if (m_pRegion->m_pRef->IsBattleField)
        return Refuse(pwError, 0x18A2);
    if (GetPartyID() || m_dwPartyMatchingID)
        return Refuse(pwError, 0x18A0);
    *pwError = 1;
    return 1;
}

BOOL CGObjPC::IsFreeForJobMode()
{
    if (!m_pStall && GetLifeState() == 1)
    {
        BYTE* pState = m_pLifeState;
        if (!pState[6] && pState[7] != 1 && pState[7] != 3)
            return 1;
    }
    return 0;
}

BOOL SiegeWorldContext_RefuseJobMode(WORD* pwError)
{
    return Refuse(pwError, 0x18A2);
}

// CGObjPC::vf415 (0x52AA90; the tick of 1 s): the counters +0x2180 / +0x203C / +0x2178, the
// attackers of the self-defence map +0x2030 (the countdown +4 of each; a party member's entry
// ends at once) and the PK state from them, the session time of state 0x11 4 (+0x202C: at 0
// the shard manager gets 0x7808 {0x300A, JID} and the player is cut, reason 4), the potions, the
// timed jobs, event 24, the stored alchemy job (+0x2210: lost by a dead player, run at the third
// tick), and the berserk bonus of a party with the flags 1 | 2: a member within 200 in body mode
// 1 with a hwan level turns the bonus (state byte 5) on.
INT_PTR CGObjPC::vf415()
{
    if (m_dw2180)
        m_dw2180--;

    int nMinCount = 1000000;
    std::map<DWORD, PC_MAP2030_VALUE>::iterator it = m_map2030.begin();
    while (it != m_map2030.end())
    {
        --it->second.dw04;
        if (m_pParty)
        {
            CGObjChar* pAttacker = CGame::FindObjectByID(it->first);
            if (pAttacker)
            {
                DWORD dwPartyID = static_cast<CGObjPC*>(pAttacker)->GetPartyID();
                if (GetPartyID() == dwPartyID)
                    it->second.dw04 = 0;
            }
        }
        int nCount = (int)it->second.dw04;
        if (nCount <= 0)
        {
            m_map2030.erase(it++);                                      // sub_4F3AB0
            continue;
        }
        if (nMinCount > nCount)
            nMinCount = nCount;
        ++it;
    }

    CInstancePC* pRecord = (CInstancePC*)m_pRecord;
    size_t nAttackers = m_map2030.size();
    if (nAttackers == 1)
    {
        if (nMinCount == 1)
        {
            if (pRecord->PKPenaltyPoint)
                SetPKState(2);
            else
                SetPKState(0);
            m_dw229C = 1;
        }
    }
    else if (m_dw229C)
    {
        ReleaseRelations();
        m_dw229C = 0;
    }
    else if (nAttackers == 0 && GetLifeState() != 2)
    {
        if (pRecord->PKPenaltyPoint)
            SetPKState(2);
        else
            SetPKState(0);
    }

    int n203C = (int)m_dw203C;
    if (n203C > 0)
    {
        m_dw203C = n203C - 1;
        if (n203C == 1)
            SetStateByte0D(0);
    }
    DWORD dw2178 = m_dw2178;
    if (dw2178)
    {
        m_dw2178 = dw2178 - 1;
        if (dw2178 == 1)
            ClearState2178();
    }

    if (m_pLifeState[0x11] == 4)
    {
        m_adw2018[5]--;
        if ((int)m_adw2018[5] <= 0)
        {
            CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
            pMsg->SetOpcode(0x7808);
            DWORD dwJID = GetJID();
            WORD wKind = 0x300A;
            pMsg->WriteBytes(&wKind, 2);
            pMsg->WriteBytes(&dwJID, 4);
            CMainProcess::SendToShardManager(pMsg);
            Disconnect(4);
        }
    }

    m_PotionRecovery.Tick();                                            // sub_49A510
    m_TimedJobMgr.Update(1.0f);
    RaiseEvent2(24, 0, this);

    if (m_MakeStuff.dw02 == 1)
    {
        if (GetLifeState() == 2)
        {
            SetCharacterState(15, 0);
            SendMakeStuffAbort(this, m_MakeStuff.by01);
            m_MakeStuff.Reset();                                        // sub_4DD990
        }
        if (m_MakeStuff.dw06 == 3)
        {
            switch (m_MakeStuff.by01)
            {
            case 1:
            case 2:
                ContinueMakeStuff();                         // sub_50A460
                break;
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
                ExecuteMakeStuff();                          // sub_506740
                break;
            case 9:
                ExecuteSocketInsert();                       // sub_5076A0
                break;
            default:
                BSAssertFail();
                break;
            }
        }
        if (m_MakeStuff.dw02 == 1)
            m_MakeStuff.dw06++;
    }

    BYTE* pParty = (BYTE*)m_pParty;
    if (pParty)
    {
        BYTE byFlags = ((const CParty*)pParty)->m_byType;
        if ((byFlags & 1) && (byFlags & 2))
        {
            // The members of the party (+0x14, the JID at +4 of each).
            PartyMemberList& lstMember = ((CParty*)pParty)->m_listMember;
            BYTE bNear = 0;
            for (PartyMemberList::iterator itMember = lstMember.begin();
                 itMember != lstMember.end(); ++itMember)
            {
                CGObjPC* pMember = CGame::FindPCByJID((*itMember)->m_Info.m_dwID);
                if (pMember != this && pMember && GetBodyMode() == 1 && m_byHwanLevel &&
                    pMember->m_byHwanLevel && pMember->GetBodyMode() == 1 &&
                    pMember->IsInRange(this, 200.0f))
                    bNear = 1;
            }
            if (m_pLifeState[5] != bNear)
                return SetBodyMode(1, 0xFF, 0.0f, bNear);
            // The original leaves what the last test of the member loop had in eax (the list
            // head when the party is empty); 0 here.
            return 0;
        }
        // The party flags not set: eax is still the party.
        return (INT_PTR)pParty;
    }
    if (m_pLifeState[5] == 1)
        return SetBodyMode(1, 0xFF, 0.0f, 0);
    // No party: eax is still the life state block.
    return (INT_PTR)m_pLifeState;
}

// CGObjPC::vf416 (0x52D9B0; the tick of the siege world): slot 415; a dead player in a running
// siege returns to town after the 180 ticks of slot 307 (+0x1CD4), log 21 {2, 0}.
int CGObjPC::vf416()
{
    // The original returns the 0 of sub_62EB50 when no siege runs; else GetLifeState's eax (the
    // high bytes of a pointer and the state) or after the log (void here) 0.
    vf415();
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning() &&
        GetLifeState() == 2)
    {
        m_dw1CD4--;
        if ((int)m_dw1CD4 <= 0)
        {
            ReturnToTown(0);                             // sub_4DF290
            GetSingleton_CLogBuilder()->LogChar(NULL, this, 21, 2, 0);
        }
    }
    return 0;
}

// CGObjPC::vf417 (0x52B030): event 14.
int CGObjPC::vf417()
{
    return RaiseEvent2(14, 0, this);
}

// CGObjPC::vf418 (0x52DA30): slot 417.
int CGObjPC::vf418()
{
    return vf417();
}
