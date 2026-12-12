#include "SR_GameServer/Object/GObjPC_MsgHandler.h"
#include "SR_GameServer/WorldContextController.h"
#include "SR_GameServer/GPackageItem.h"          // CGShopAppGroup::SendStockInfo
#include "SR_GameServer/ShopAppFactory.h"        // CGShopFactory
#include "SR_GameServer/UsedObjectLimit.h"       // CUsedObjectLimit (service objects)

#include "BSLib/StdextHash.h"
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerCommon/GuildCommon.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/GuildCommon.h"          // GUILD_WAR_REQUEST, GuildWarRequest_ReadFromMsg
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"          // CGObjPC::GetGuildID
#include "SR_GameServer/FleaMarket.h"          // CGObjPC::NotifyIfBlocked
#include "SR_GameServer/FMarketManager.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/AssociationReputationMgr.h"
#include "SR_GameServer/GItemExpendable.h"     // CTimedJobManager::HasEntry, CGuild::GetLevelChecked, ...
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjNPCNPC.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPCProvidedB.h"     // GS_DATETIME
#include "SR_GameServer/Vote.h"                // CVoteManager::Vote

#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/GObjCOS_Pet.h"
#include "SR_GameServer/GObjPC_Calls.h"
#include "SR_GameServer/GObjPC_COSManager.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/Game.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/PCClientConfig.h"
#include "SR_GameServer/AsyncQuery_ItemQuotation.h"
#include "SR_GameServer/OpenMarketAgent.h"          // CTimedJobManager::FindByCategory
#include "SR_GameServer/OpenMarketMgr.h"
#include "BSNet/IBSNet.h"
#include "SR_GameServer/GObjPC_Party.h"
#include <windows.h>
#include "ServerCommon/PartyInfo.h"
#include "Common/Framework/MassiveMsg.h"
#include "SR_GameServer/BattleArena.h"
#include "SR_GameServer/BattleArenaInfoPoint.h"
#include "SR_GameServer/GObj.h"                // CGObjPC::GetPartyID
#include "SR_GameServer/GObjPCProvidedA.h"
#include "SR_GameServer/Transaction.h"         // sPartyMember
#include <set>
#include "ServerCommon/TrainingCampCommon.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/GObjPCTokenMap.h"        // Timestamp_GetSpanToNow
#include "SR_GameServer/GObjPCState.h"         // CGObjPC::CheckCreateCamp ..
#include "SR_GameServer/TrainingCamp.h"
#include "SR_GameServer/GStorageOP.h"
#include "SR_GameServer/GObjRelationMgr.h"     // CGObjChar::GetPlacePos
#include <string.h>
#include "ServerCommon/ByteStream.h"
#include "SR_GameServer/AsyncQuery_Trijob.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/GObjExtern.h"          // CGObjChar::Sub5237A0
#include "SR_GameServer/Messenger.h"            // CMessenger::RequestAddFriend
#include "SR_GameServer/WhisperManager.h"
#include "SR_GameServer/UserMsgDumpMgr.h"
#include <stdio.h>
#include "SR_GameServer/BuyBackItem.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GameWorld_Siege.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/GStorageOPPool.h"
#include "SR_GameServer/TradeMgr.h"
#include <math.h>
#include "ServerCommon/RefDataQuest.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/Party.h"
#include <winsock2.h>
#include <stdlib.h>
#include <map>
#include "SR_GameServer/OverlappedJobMgr.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GCharAbnormalStatusMgr.h"
#include "SR_GameServer/GObjPC_2.h"
#include "SR_GameServer/GObjSiegeStruct.h"
#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/ParamKeeper.h"
#include "BSNet/NetEngineLog.h"
#include "SR_GameServer/Formulae.h"
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GObjNPC.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/AsyncJobMgr.h"            // AJ_POINT_RECORD::Get48
#include "SR_GameServer/GObjPC_Teleport.h"
#include <list>
#include "ServerCommon/RefDataObj.h"
#include <stdarg.h>
#include "BSLib/Util/TimeSpan.h"
#include "SR_GameServer/AsyncQuery_Siege.h"
#include "SR_GameServer/MapFind.h"
#include "NavMesh_new/RegionManagerBody.h"
#include <algorithm>
#include <direct.h>
#include "ServerFramework/ServerBody.h"
#include "ServerCommon/ShardInfo.h"
#include "SR_GameServer/TrijobMgr.h"            // GameInit_60C6C0
#include "SR_GameServer/TriggeredActor.h"
#include "SR_GameServer/ServerEvent_Middleman.h"
#include "SR_GameServer/WorldMap.h"
#include "SR_GameServer/GPackageItem.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/TJ_PremiumKeeper.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include "SR_GameServer/QuestManager.h"
#include "SR_GameServer/BattleArenaInfoFlag.h"
#include "SR_GameServer/EventArg.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/MessengerMgr.h"
#include "SR_GameServer/SkillData.h"              // Skill::sSkillActor::End
#include "SR_GameServer/TJ_CompositeItemKeeper.h"   // COMPOSITE_WORK_*

// GObjPC_Guild.cpp: the guild and union requests of a player (part 42). The requests are
// checked here and carried out by the guild manager (CGuildManager 0xD6A994); the guild of the
// player is m_pGuildMember (+0x1CBC).

// GObjPC_Requests.cpp: NPC and COS requests of a player (part 41) and the COS release.

// GObjPC_Party.cpp: the party requests of a player and the checks the party manager asks for
// (part 42). The party itself belongs to CPartyManager (0xD6A990); the party object of the
// player is m_pParty (+0x0C the JID of the master, BYTE +0x10 the flags, +0x1C the member
// count).

// GObjPC_TrainingCampReq.cpp: the training camp (academy) requests of a player (part 43,
// 0xB470 .. 0xB47E and the 0x7C84 notice).

// GObjPC_FMarket.cpp: the stall (flea market) of a player: its state on the player and the open,
// change, visit and leave requests (part 42). The stall itself is CFleaMarket (FleaMarket.cpp).

// GObjPC_Trijob.cpp: the job (trader / hunter / thief) requests of a player at the job NPCs
// (part 42, 0xB0E1 .. 0xB0E6). The database work goes through AQ_Trijob (AQTrijob.h), its
// answers through GObjPC_Query.cpp.

// GObjPC_Messenger.cpp: the messenger requests of a player (part 42): checked here and carried
// out by the messenger manager (CMessengerMgr, GetSingleton_CMessengerMgr).

// GObjPC_Msg.cpp: the message dispatch of a player (slot 376), slot 422 and the logout.

// GObjPC_NPCTalk.cpp: the talk with an NPC (the interaction request 0xB046, the close request
// and the menu end 0xB04B) and the menu end of the observers of a character.

// GObjPC_StorageOp.cpp: the storage operation request of a player (slot 386), the equipment
// changes after an operation and the post of the storage updater job.

// GObjPC_Trade.cpp: the trade requests of a player (part 42): the request to the other player
// and the confirm, exchange and cancel steps of CTradeMgr (TradeMgr.cpp).

// GObjPC_Quest.cpp: the quest, spot and catch slots of CGObjPC (0x4ECE50 .. 0x4ED660, 0x4ED100
// .. 0x4ED160, 0x4EF030, 0x4F03B0 .. 0x4F0400). Most of them hand their arguments to the quest
// manager (+0x1D98), the spot manager (+0x1DE8) or the COS of the player (+0x1CE8).

// The lookups of the game server's reference data (CReferenceData, GS121) that the game
// uses: the maps are reached by their offsets until the class is ported.

// GObjPC_CallUser.cpp: the party call requests of a player (part 43, 0xB518 .. 0xB51D).

// GObjPC_Select.cpp: the select requests of a player that answer 0xB045 (the target of another
// player, the select through the world controller, the select of the siege world controller)
// and the resurrection request.

// GObjPC_SkillReq.cpp: the skill block requests of a player (part 42): the mastery request, the
// berserk request and the two skill restoration item requests. The work is done by the skill
// block of the player (CGCharSkillBlock +0xA30, GS62 / GS63).

// The experience of a player: CGObjPC slot 92 (OffsetExpPoint: experience, level up / down,
// skill experience), the level change (sub_4E4D90) and the Hwan count (sub_4E4D00).

// GObjPC_OpenMarket.cpp: the open market search of a player (part 43). The search contexts
// belong to COpenMarketMgr (g_pOpenMarketMgr 0xD6A958, OpenMarket.h).

// GObjPC_Siege.cpp: the fortress war requests of a player (part 43): the siege NPC request
// (0xB05E), the jobs of the GM command 32 and the fortress teleport (0xB05D).

// GObjPC_StatPoints.cpp: the stat point requests of a player (strength 0xB050, intellect
// 0xB051) and the investment of stat points.

// ---------------------------------------------------------------------------------------------
// The lookups of the game world (CGame, g_pGame) and of the object factory

// GObjPC_Shard.cpp: the requests a player sends through the shard manager (0xBC00 relays
// sub_4EE090 / sub_4EE1D0, the temple reputation slots 201 / 202) and the silk of the player
// (the three amounts m_adw2188, 0xAA00 from the shard manager).

// GObjPC_NPCService.cpp: the repair and the designated teleport point requests of a player at an
// NPC (part 42).

// GObjPC_FreeBattle.cpp: the free battle team request of a player (part 43, 0xB516). Joining a
// team (1 .. 5) starts the state 0x13 job (CGObjPC::StartState13Job); team 0 while the state runs
// ends it (CGObjChar::SetStateByte13). The team itself is set when the job is done (GObjPC_Cmd.cpp).

// GObjPC_UseItem.cpp: the item use request of a player (part 41, "PC::UseItem").

namespace
{

const WORD MSG_GUILD_CREATE_ACK     = 0xB0F0;

const WORD MSG_GUILD_DISBAND_ACK    = 0xB0F1;

const WORD MSG_GUILD_LEAVE_ACK      = 0xB0F2;

const WORD MSG_GUILD_INVITE_ACK     = 0xB0F3;

const WORD MSG_GUILD_KICK_ACK       = 0xB0F4;

const WORD MSG_GUILD_B0F9_ACK       = 0xB0F9;

const WORD MSG_GUILD_B0FA_ACK       = 0xB0FA;

const WORD MSG_GUILD_B0FB_ACK       = 0xB0FB;

const WORD MSG_GUILD_B0FD_ACK       = 0xB0FD;

const WORD MSG_GUILD_B0FF_ACK       = 0xB0FF;

const WORD MSG_GUILD_B103_ACK       = 0xB103;

const WORD MSG_GUILD_B104_ACK       = 0xB104;

const WORD MSG_GUILD_B105_ACK       = 0xB105;

const WORD MSG_GUILD_VOTE_ACK       = 0xB107;

const WORD MSG_GUILD_WAR_ACK        = 0xB110;

const WORD MSG_GUILD_B113_ACK       = 0xB113;

const WORD MSG_GUILD_B114_ACK       = 0xB114;

const WORD MSG_GUILD_B250_ACK       = 0xB250;

const WORD MSG_GUILD_B251_ACK       = 0xB251;

const WORD MSG_GUILD_STORAGE_ACK    = 0xB252;

const WORD MSG_GUILD_B256_ACK       = 0xB256;

const WORD MSG_GUILD_B258_ACK       = 0xB258;

const WORD MSG_GUILD_B259_ACK       = 0xB259;

const WORD MSG_GUILD_INFO_ACK       = 0xB501;

const WORD GUILD_ERROR_INVALID      = 3;

const WORD GUILD_ERROR_BUSY         = 0x4C06;

const WORD GUILD_ERROR_DEAD         = 0x4C07;

const WORD GUILD_ERROR_STATE        = 0x4C09;

const WORD GUILD_ERROR_LEVEL        = 0x4C0A;

const WORD GUILD_ERROR_GOLD         = 0x4C0C;

const WORD GUILD_ERROR_NO_GUILD     = 0x4C0D;

const WORD GUILD_ERROR_SAME_GUILD   = 0x4C12;

const WORD GUILD_ERROR_FULL         = 0x4C13;

const WORD GUILD_ERROR_IN_GUILD     = 0x4C17;

const WORD GUILD_ERROR_NAME_LENGTH  = 0x4C18;

const WORD GUILD_ERROR_PERMISSION   = 0x4C1E;

const WORD GUILD_ERROR_PENALTY      = 0x4C3C;

const WORD GUILD_ERROR_JOIN_PENALTY = 0x4C3D;

const WORD GUILD_ERROR_NOT_LOCKER   = 0x4C49;

const WORD GUILD_ERROR_GUILD_LEVEL  = 0x4C4A;

const WORD GUILD_ERROR_TARGET_JOB   = 0x4C56;

const WORD GUILD_ERROR_JOB          = 0x4C57;

const WORD GUILD_ERROR_DISBAND      = 0x4C70;

const WORD GUILD_ERROR_SIEGE_INVITE = 0x4C71;

const WORD GUILD_ERROR_SIEGE_LEAVE  = 0x4C72;

const WORD GUILD_ERROR_SIEGE_KICK   = 0x4C73;

const WORD GUILD_ERROR_SIEGE_DISBAND = 0x4C74;

const WORD GUILD_ERROR_SIEGE_B0FB   = 0x4C75;

const WORD GUILD_ERROR_SIEGE_B0FD   = 0x4C77;

// The guild interaction of an NPC, the target filters, the founding costs.
const BYTE NPC_INTERACTION_GUILD    = 15;

const DWORD TARGET_FILTER_PLAYER    = 38;

const DWORD TARGET_FILTER_NPC       = 0x146;

const BYTE GUILD_MIN_LEVEL          = 20;

const __int64 GUILD_CREATE_GOLD     = 500000;

// The timed job of the guild penalty (TIMED_JOB_PENALTY, ID 1), the job state without a job.
const int TIMED_JOB_GUILD_PENALTY   = 1;

const BYTE JOB_STATE_NONE           = 4;

// The member permissions of sub_5D0F80.
const DWORD GUILD_PERMISSION_INVITE = 1;

const DWORD GUILD_PERMISSION_KICK   = 2;

// The modes of GuildManager_RemoveMember.
const int GUILD_REMOVE_LEAVE        = 1;

const int GUILD_REMOVE_KICK         = 2;

// The siege test of the guild requests: while a siege runs the guild of the ID must pass
// sub_635470.
inline BOOL PC_PassesSiegeGuild(DWORD dwGuildID)
{
    CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
    if (!pMgr->IsSiegeRunning())
        return TRUE;
    return GetSingleton_CSiegeFortressMgr()->Sub635470(dwGuildID);
}

// The failure answer of a request whose rest is skipped first.
void SendRefused(CGObjPC* pPC, CMsg* pMsg, WORD wOpcode, WORD wError)
{
    pMsg->SkipRemaining();
    pPC->SendError(wOpcode, wError);
}

}  // namespace

// The requests of one shape: the guild NPC of the request, then the job of the guild manager.
// An NPC that is not found or offers no guild interaction is answered with 3 (the rest of the
// request skipped when bSkipOnNPCError is set); a refusal of the manager with its error
// (CGObjPC::OnGuildNPCRequest; GObjPC.h declares the struct).
typedef WORD (*GUILD_NPC_JOB)(CGObjPC* pPC);

struct GUILD_NPC_REQUEST
{
    WORD            wAck;
    GUILD_NPC_JOB   pfnJob;
    BOOL            bSkipOnNPCError;
};

namespace
{

const GUILD_NPC_REQUEST s_ReqB0FA = { MSG_GUILD_B0FA_ACK, CGuildManager::RequestLevelUp, FALSE };

const GUILD_NPC_REQUEST s_ReqB105 = { MSG_GUILD_B105_ACK, CGuildManager::RequestMasterElection,
                                      TRUE };

const GUILD_NPC_REQUEST s_ReqB250 = { MSG_GUILD_B250_ACK, &CGuildManager::RequestB250, TRUE };

const GUILD_NPC_REQUEST s_ReqB251 = { MSG_GUILD_B251_ACK, &CGuildManager::RequestB251, TRUE };

const GUILD_NPC_REQUEST s_ReqB114 = { MSG_GUILD_B114_ACK, &CGuildManager::Sub5C72A0, TRUE };

const GUILD_NPC_REQUEST s_ReqB113 = { MSG_GUILD_B113_ACK, &CGuildManager::RequestB113, TRUE };

}  // namespace

void CGObjPC::OnGuildNPCRequest(CMsg* pMsg, const GUILD_NPC_REQUEST& request)
{
    CGObjChar* pNPC;
    if (!FindGuildNPC(pMsg, &pNPC))
    {
        if (request.bSkipOnNPCError)
            pMsg->SkipRemaining();
        SendError(request.wAck, GUILD_ERROR_INVALID);
        return;
    }
    GetSingleton_CGuildManager();
    WORD wResult = request.pfnJob(this);
    if (wResult != 1)
        SendError(request.wAck, wResult);
}

// The NPC of the request's first DWORD for an interaction of the player and its interaction 15
// (the find of the set +0x1C78 is inlined in the handlers).
BOOL CGObjPC::FindGuildNPC(CMsg* pMsg, CGObjChar** ppNPC)
{
    DWORD dwNPCID = pMsg->ReadForwardOnly<DWORD>();
    *ppNPC = NULL;
    if (FindInteractionNPC(ppNPC, dwNPCID) != 1)
        return FALSE;
    const std::set<BYTE>& setInteraction = (*ppNPC)->m_setInteractionPerGObj;
    return setInteraction.find(NPC_INTERACTION_GUILD) != setInteraction.end();
}

// The CharID of the player (slot 224).
DWORD CGObjPC::CharID()
{
    return (DWORD)GetID64();
}

CGuildCommon* CGObjPC::Guild()
{
    return (CGuildCommon*)m_pGuildMember;
}

// The shop groups: CShopAppFactory::FindGroup (0x411C60) / FindGroupByNPC (sub_619C10) of the
// game's CGShopFactory (ShopAppFactory.h); the groups are CGShopAppGroup objects
// (CGShopAppGroup::SendStockInfo sub_6199A0, GPackageItem.h).

// The service objects of the service set of a player (+0x1DFC, the entry's +0x14) are the
// limited use works (CUsedObjectLimit, UsedObjectLimit.h; chunk 110 replaced the placeholders):
// sub_653F70 the count byte (GetRemainCount), sub_653F20 one use (UseOnce), slot 7 (+0x1C) the
// request with the message (Use), sub_654790 the second request (UseAvatarNotice).

// sub_669350 is CBattleArenaManager::OnPlayerRequest (BattleArenaInfoFlag.h, chunk 110).

namespace
{

const WORD MSG_MOUNT_ACK            = 0xB0CB;

const WORD MSG_GACHA_ACK            = 0xB118;

const WORD MSG_INTERACTION18_ACK    = 0xB119;

const WORD MSG_SERVICE_USE_ACK      = 0xB15F;

const WORD MSG_SERVICE_USE2_ACK     = 0xB160;

const WORD MSG_SILKMALL_SHOP_ACK    = 0xB121;

const WORD MSG_BUY_BACK_ACK         = 0xB168;

const WORD MSG_CHEST_ACK            = 0xB03C;

const WORD MSG_COS_STORE_ACK        = 0xB116;

const WORD MSG_COS_RENAME_ACK       = 0xB117;

const WORD MSG_PET_OPTION_ACK       = 0xB420;

const WORD MSG_COS_RELEASE_ACK      = 0xB0C6;

const WORD MSG_COS_SELL_ACK         = 0xB0C7;

// The longest COS name.
const size_t COS_NAME_MAX           = 12;

// The highest price of a sold cart.
const int  COS_SELL_PRICE_MAX       = 10000000;

const WORD MSG_PARTY_CREATE_ACK     = 0xB060;

const WORD MSG_PARTY_INVITE_ACK     = 0xB062;

const WORD MSG_PARTY_MATCHING_A_ACK = 0xB06C;

const WORD MSG_PARTY_MATCHING_B_ACK = 0xB06D;

const WORD PARTY_ERROR_INVALID      = 3;

const WORD PARTY_ERROR_BUSY         = 0x2C06;

const WORD PARTY_ERROR_STATE        = 0x2C09;

const WORD PARTY_ERROR_LEVEL        = 0x2C0A;

const WORD PARTY_ERROR_IN_PARTY     = 0x2C12;

const WORD PARTY_ERROR_FULL_EXP     = 0x2C13;

const WORD PARTY_ERROR_FULL         = 0x2C14;

const WORD PARTY_ERROR_OTHER_PARTY  = 0x2C18;

const WORD PARTY_ERROR_BLOCKED      = 0x2C19;

const WORD PARTY_ERROR_NO_MATCHING  = 0x2C1C;

const WORD PARTY_ERROR_NOT_MASTER   = 0x2C1D;

const WORD PARTY_ERROR_TRADE        = 0x2C1F;

const WORD PARTY_ERROR_JOB          = 0x2C24;

const WORD PARTY_ERROR_STALL        = 0x2C25;

const WORD PARTY_ERROR_STATE_13     = 0x2C26;

const WORD PARTY_ERROR_ARENA_TEAM   = 0x2C28;

const WORD PARTY_ERROR_WORLD        = 0x2C29;

// The job block of the party, the target filter, the lowest level of a party master.
const DWORD QB_BLOCK_PARTY          = 0x1000;

const DWORD TARGET_FILTER_PARTY     = 38;

const BYTE PARTY_MIN_LEVEL          = 5;

// The life state of a living player, the job state without a job.
const BYTE LIFE_STATE_ALIVE         = 1;

const BYTE LIFE_STATE_DEAD          = 2;

// The party flags: bit 0 the experience is shared (8 members, else 4), bit 2 every member may
// invite.
const BYTE PARTY_FLAG_SHARE_EXP     = 0x01;

const BYTE PARTY_FLAG_ANY_INVITES   = 0x04;

// The kick of a member by the master (CPartyManager's leave mode).
const int PARTY_LEAVE_KICKED        = 4;

// The trade / stall states of the state block (+7 the trade kind, +6 the stall state) that
// keep a player from a party: 1 / 3 trading, 4 a stall, other values busy.
inline WORD PC_CheckTradeState(BYTE byTrade)
{
    if (byTrade == 1 || byTrade == 3)
        return PARTY_ERROR_TRADE;
    if (byTrade == 4)
        return PARTY_ERROR_STALL;
    return PARTY_ERROR_BUSY;
}

const WORD MSG_CAMP_CREATE_ACK      = 0xB470;

const WORD MSG_CAMP_B471_ACK        = 0xB471;

const WORD MSG_CAMP_INVITE_ACK      = 0xB472;

const WORD MSG_CAMP_KICK_ACK        = 0xB473;

const WORD MSG_CAMP_LEAVE_ACK       = 0xB474;

const WORD MSG_CAMP_GRADUATE_ACK    = 0xB475;

const WORD MSG_CAMP_GRADUATE2_ACK   = 0xB476;

const WORD MSG_CAMP_B477_ACK        = 0xB477;

const WORD MSG_CAMP_B478_ACK        = 0xB478;

const WORD MSG_CAMP_B47D_ACK        = 0xB47D;

const WORD MSG_CAMP_B47E_ACK        = 0xB47E;

const WORD CAMP_ERROR_INVALID       = 3;

const WORD CAMP_ERROR_STATE         = 5;

const WORD CAMP_ERROR_NO_CAMP       = 0x680B;

const WORD CAMP_ERROR_MENTOR_FULL   = 0x6810;

const WORD CAMP_ERROR_NO_MEMBER     = 0x6815;

const WORD CAMP_ERROR_NOT_LEADER    = 0x6816;

const WORD CAMP_ERROR_LEVEL         = 0x681A;

const WORD CAMP_ERROR_CREATE_WAIT   = 0x681C;

const WORD CAMP_ERROR_B471_WAIT     = 0x681D;

const WORD CAMP_ERROR_KICK          = 0x6820;

const WORD CAMP_ERROR_LEAVE         = 0x6821;

const WORD CAMP_ERROR_GRADUATE      = 0x6822;

const WORD CAMP_ERROR_TRAINEE_FULL  = 0x6828;

// The interaction of the camp NPC, the target filter of the invitation.
const BYTE NPC_INTERACTION_CAMP     = 3;

// The levels: a trainee up to 39 (graduates at 40), a mentor up to 59 (graduates at 60).
const BYTE CAMP_TRAINEE_MAX_LEVEL   = 0x27;

const BYTE CAMP_MENTOR_MAX_LEVEL    = 0x3B;

// dword_ADE9A4: the value of the rating a graduating trainee gives (index 0 .. 4).
const int s_anTraineeRating[5] = { -3, -1, 1, 3, 5 };

// The answer {2, error, DWORD} of the refusals that carry the DWORD of the check.
void SendRefusedWithValue(CGObjPC* pPC, WORD wOpcode, WORD wError, DWORD dwValue)
{
    CMsg* pAck = pPC->AllocMsgForPeer(wOpcode);
    BYTE byResult = 2;
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&wError, 2);
    pAck->WriteBytes(&dwValue, 4);
    pPC->SendMsgToPeer(pAck);
}

inline void AssertCampManager()
{
    if (!g_pTrainingCampManager)
        BSAssertFail();
}

const WORD MSG_FMARKET_OPEN_ACK     = 0xB0B1;

const WORD MSG_FMARKET_ENTER_ACK    = 0xB0B3;

const WORD MSG_FMARKET_LEAVE_ACK    = 0xB0B5;

const WORD MSG_FMARKET_CHANGE_ACK   = 0xB0BA;

// The trade / stall state of the player (state block +6).
const BYTE FMARKET_STATE_NONE       = 0;

const BYTE FMARKET_STATE_VISITOR    = 2;

const BYTE FMARKET_STATE_OWNER      = 4;

const WORD FMARKET_ERROR_NOT_IN     = 0x3C0F;

const WORD FMARKET_ERROR_NOT_HERE   = 0x3C16;

const WORD FMARKET_ERROR_CLOSED     = 0x3C2A;

const WORD FMARKET_ERROR_BLOCKED    = 0x3C32;

const WORD FMARKET_ERROR_BLOCKED2   = 0x3C33;

const WORD FMARKET_ERROR_RIDING     = 0x3C34;

const WORD FMARKET_ERROR_STATE_C    = 0x3C39;

const WORD FMARKET_ERROR_JOB        = 0x3C3B;

// The reasons of a close with their own log kind.
const WORD FMARKET_CLOSE_LEAVE_WORLD = 0x3C15;

const WORD FMARKET_CLOSE_BY_OWNER   = 0x3C17;

const WORD FMARKET_CLOSE_SOLD_OUT   = 0x3C2F;

// The log operations of the stall.
const BYTE LOG_OP_FMARKET_OPEN      = 0x46;

const BYTE LOG_OP_FMARKET_CLOSE     = 0x47;

// The job block of the stall requests, the target filter, the visit distance.
const DWORD QB_BLOCK_FMARKET        = 0x200;

const DWORD TARGET_FILTER_FMARKET   = 38;

const double FMARKET_MAX_DISTANCE   = 100.0;

const BYTE MOTION_STATE_SIT         = 4;

// The answer {1} of a request.
void SendOk(CGObjPC* pPC, WORD wOpcode)
{
    CMsg* pAck = pPC->AllocMsgForPeer(wOpcode);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    pPC->SendMsgToPeer(pAck);
}

}  // namespace

int CParty::GetMemberCount() const
{
    return (int)m_listMember.size();
}

BYTE CParty::GetFlags() const
{
    return m_byType;
}

DWORD CParty::GetMasterJID() const
{
    return m_dwMasterJID;
}

// The NPC of the request's first DWORD for an interaction of the player and its interaction 3
// (the find of the set +0x1C78 is inlined in the handlers).
BOOL CGObjPC::FindCampNPC(CMsg* pMsg)
{
    DWORD dwNPCID = pMsg->ReadForwardOnly<DWORD>();
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwNPCID) != 1)
        return FALSE;
    const std::set<BYTE>& setInteraction = pNPC->m_setInteractionPerGObj;
    return setInteraction.find(NPC_INTERACTION_CAMP) != setInteraction.end();
}

// The world / layer DWORD of the player is one where the party manager refuses parties.
BOOL CGObjPC::IsInNoPartyWorld()
{
    GOBJ_POSITION pos;
    DWORD dwWorld = *(const DWORD*)GetWorldID(&pos);
    return GetSingleton_CGameWorldMgr()->Sub5F6C90(dwWorld);
}

CFleaMarket* CGObjPC::GetStall()
{
    return (CFleaMarket*)m_pStall;
}

// sub_572340 (quest manager in ebx; GObjPC_QuestManager.cpp): 1 refuses leaving the job (0x482E).

// sub_60E1E0 / sub_60E200: PC_TRIJOB_BLOCK::GetReward / ClearReward (GObjPC.h).
// sub_60E3D0 (chunk 66): PC_TRIJOB_BLOCK::GetSafeTradeAbleCount (GObjPC.h; the state sends its
// low byte).
// sub_60E4D0: PC_TRIJOB_BLOCK::GetSafeTradeStatus (GObjPC.h).

// sub_5B9750: CAssociationReputationMgr::GetReputation (AssociationReputationMgr.h).

namespace
{

const WORD MSG_TRIJOB_JOIN_ACK      = 0xB0E1;

const WORD MSG_TRIJOB_LEAVE_ACK     = 0xB0E2;

const WORD MSG_TRIJOB_NICKNAME_ACK  = 0xB0E3;

const WORD MSG_TRIJOB_RANKING_ACK   = 0xB0E4;

const WORD MSG_TRIJOB_REWARD_ACK    = 0xB0E5;

const WORD MSG_TRIJOB_OLD_DATA_ACK  = 0xB0E6;

// The interaction kinds of the job NPCs (CGObjChar::HasInteraction): job types 1 .. 3.
const BYTE INTERACTION_TRIJOB_FIRST = 20;

const WORD TRIJOB_ERR_GOLD          = 0x4807;

const WORD TRIJOB_ERR_INTERACTION   = 0x480F;

const WORD TRIJOB_ERR_LEVEL         = 0x4819;

const WORD TRIJOB_ERR_HAS_JOB       = 0x4820;

const WORD TRIJOB_ERR_NO_JOB_STATE  = 0x4822;

const WORD TRIJOB_ERR_NAME          = 0x4823;

const WORD TRIJOB_ERR_SERVICE       = 0x4824;

const WORD TRIJOB_ERR_TYPE          = 0x4828;

const WORD TRIJOB_ERR_NO_REWARD     = 0x482A;

const WORD TRIJOB_ERR_QUEST         = 0x482E;

// The lowest level that may join a job; the fee is 5000 per level above it.
const BYTE TRIJOB_MIN_LEVEL         = 20;

const int  TRIJOB_JOIN_FEE          = 5000;

// A new nick name costs 50000 per level when the player has one.
const int  TRIJOB_RENAME_FEE        = 50000;

// The length of a nick name (2 .. 12).
const size_t TRIJOB_NAME_MIN        = 2;

const size_t TRIJOB_NAME_MAX        = 12;

// The job state slot 71 answers for a player in a job.
const BYTE TRIJOB_JOB_STATE         = 4;

// A player who leaves a hunter / thief job may not join for a week (timed job 2 / 2).
const DWORD TRIJOB_REJOIN_DELAY     = 604800;

// The ranking data of the reference data (CReferenceData +0x990 by job type for kind 0,
// +0x9A0 for kind 1): the packet bytes of one ranking.
struct TRIJOB_RANKING_DATA
{
    void*   pVtbl;          // +00
    BYTE*   pData;          // +04
    int     nPos;           // +08
    int     nSize;          // +0C
    int     nCapacity;      // +10
};

inline std::vector<TRIJOB_RANKING_DATA*>* RefData_TrijobRankings(CReferenceData* pRef,
                                                                 int nOffset)
{
    return (std::vector<TRIJOB_RANKING_DATA*>*)((BYTE*)pRef + nOffset);
}

// The answer of the job request with the job data, posted with the flag; 2 when the job cannot be
// built or posted.
BOOL PostTrijobJob(CGObjPC* pPC, int nKind, const TRIJOB_JOB_DATA& data, int nPostFlag)
{
    AQ_Trijob* pJob = AQ_Trijob::Alloc();
    if (!pJob->Init(pPC, nKind, data))
    {
        pJob->ReturnToPool();
        return FALSE;
    }
    return GameDBJob_Post(pJob, nPostFlag);
}

void SendNickNameError(CGObjPC* pPC, WORD wError, BYTE byKind, const std::string& strName)
{
    CMsg* pAck = pPC->AllocMsgForPeer(MSG_TRIJOB_NICKNAME_ACK);
    BYTE byFlag = 2;
    pAck->WriteBytes(&byFlag, 1);
    pAck->WriteBytes(&wError, 2);
    pAck->WriteBytes(&byKind, 1);
    *pAck << strName.c_str();
    pPC->SendMsgToPeer(pAck);
}

void SendRankingError(CGObjPC* pPC, WORD wError, BYTE byType, BYTE byKind)
{
    CMsg* pAck = pPC->AllocMsgForPeer(MSG_TRIJOB_RANKING_ACK);
    BYTE byFlag = 2;
    pAck->WriteBytes(&byFlag, 1);
    pAck->WriteBytes(&wError, 2);
    pAck->WriteBytes(&byType, 1);
    pAck->WriteBytes(&byKind, 1);
    pPC->SendMsgToPeer(pAck);
}

void SendRewardError(CGObjPC* pPC, WORD wError, BYTE byOp)
{
    CMsg* pAck = pPC->AllocMsgForPeer(MSG_TRIJOB_REWARD_ACK);
    BYTE byFlag = 2;
    pAck->WriteBytes(&byFlag, 1);
    pAck->WriteBytes(&wError, 2);
    pAck->WriteBytes(&byOp, 1);
    pPC->SendMsgToPeer(pAck);
}

// ---------------------------------------------------------------------------------------------
// Part 43: the trijob state, the AP icon and the association reputation


const WORD MSG_TRIJOB_STATE         = 0x34D5;

const WORD MSG_AP_ICON_STATUS       = 0x34E1;

const WORD MSG_ASSOCIATION_INFO_ACK = 0xB4DF;

const WORD MSG_ASSOCIATION_REP_ACK  = 0xB4E0;

// The level from which the AP icon and the association data are shown.
const BYTE ASSOCIATION_MIN_LEVEL    = 0x69;

// The temples whose game world shows the AP icon (INS_TEMPLE_SELK is compared first, with
// CompareStringA inline).
const char* const s_apszTempleWorld[] =
{
    "INS_TEMPLE_NEIT", "INS_TEMPLE_ANUB", "INS_TEMPLE_ISIS", "INS_TEMPLE_HARO",
    "INS_TEMPLE_SETH", "INS_TEMPLE_DEFAULT",
};

void WriteReputation(CMsg* pMsg, const ASSOCIATION_REPUTATION& rep)
{
    for (int i = 0; i < 9; ++i)
        pMsg->WriteBytes(&rep.ab[i], 1);
    pMsg->WriteBytes(&rep.dw0C, 4);
    pMsg->WriteBytes(&rep.dw10, 4);
}

void SendAssociationFailure(CGObjPC* pPC, CMsg* pAck, BYTE byError)
{
    BYTE byFailed = 1;
    pAck->WriteBytes(&byFailed, 1);
    pAck->WriteBytes(&byError, 1);
    pPC->SendMsgToPeer(pAck);
}

const WORD MSG_MESSENGER_B302_ACK   = 0xB302;

const WORD MSG_MESSENGER_B304_ACK   = 0xB304;

const WORD MSG_MESSENGER_B308_ACK   = 0xB308;

const WORD MSG_MESSENGER_B309_ACK   = 0xB309;

const WORD MSG_MESSENGER_B30A_ACK   = 0xB30A;

const WORD MSG_MESSENGER_MAIL_ACK   = 0xB30C;

const WORD MESSENGER_ERROR_NAME     = 0x6410;

const WORD MESSENGER_ERROR_LEVEL    = 0x6415;

const WORD MESSENGER_ERROR_NO_GUILD = 0x6416;

// The kinds of the guild mail: 1 the listed guild members (guild level 3), 2 any names (guild
// level 4).
const BYTE GUILD_MAIL_MEMBERS       = 1;

const BYTE GUILD_MAIL_ANY           = 2;

}  // namespace

// The message handlers of a player, indexed by the low 11 bits of the opcode (0xCD3D08, 8-byte
// member pointers; zero in the image, filled by the dynamic initializer PC_MSG_TABLE_INIT below).
typedef int (CGObjPC::*PFN_PC_MSG_HANDLER)(CMsg* pMsg);

namespace
{

// The message of a suspected user (sub_527710): UserMsgDumpMgr.h.


const WORD MSG_LOGOUT_ACK           = 0xB005;

const WORD LOGOUT_ERR_STATE         = 0x801;

const WORD LOGOUT_ERR_TELEPORT      = 0x802;

}  // namespace

// sub_60E800: PC_TRIJOB_BLOCK::OnTalkEnd (GObjPC.h).

namespace
{

const WORD MSG_NPC_TALK_ACK         = 0xB046;

const WORD MSG_NPC_MENU_END         = 0xB04B;

const WORD NPC_TALK_ERR_BUSY        = 0x1C0B;

const WORD NPC_TALK_ERR_TARGET      = 3;

const WORD NPC_TALK_ERR_NO_INTERACT = 5;

const WORD NPC_TALK_ERR_TRIJOB      = 0x1C26;

const WORD NPC_MENU_ERR_NOT_TALKING = 0x1C0D;

// The talk states of a player (state block byte 6).
const BYTE PC_STATE_TALK            = 5;

const BYTE PC_STATE_MENU            = 6;


// Util_StrCompareLocale (0x426F30, pszA in edi, pszB in esi): 0 when the strings are equal.
inline int Util_StrCompareLocale(const char* pszA, const char* pszB)
{
    int nLenB = lstrlenA(pszB);
    int nLenA = lstrlenA(pszA);
    return CompareStringA(0x400, 0, pszA, nLenA, pszB, nLenB) - 2;
}

// The timed job of kind 7 of a player is registered again when it has one.
void RenewTradeTimedJob(CGObjPC* pPC)
{
    if (pPC->HasTimedJob(TIMED_JOB_SPECIAL_TRADE, 0))
    {
        pPC->m_TimedJobMgr.RemoveTradeJob();
        if (!pPC->RegisterTimedJob(TIMED_JOB_SPECIAL_TRADE, 1, 0, 0, 0, 0, 0, 0, 0, 0))
            BSAssertFail();
    }
}

void SendMenuEnd(CGObjChar* pChar)
{
    CMsg* pMsg = pChar->AllocMsgForPeer(MSG_NPC_MENU_END);
    BYTE byOk = 1;
    pMsg->WriteBytes(&byOk, 1);
    pChar->SendMsgToPeer(pMsg);
}

}  // namespace

// The block of the trijob of a player (+0x1FB4); the original tests its address for NULL.
PC_TRIJOB_BLOCK* CGObjPC::GetTrijobBlock()
{
    return &m_Trijob;
}

// The storage operation handlers of a player, indexed by the operation byte (0xCD3B58, 0x36
// 8-byte member pointers; zero in the image, filled by the dynamic initializer below).
typedef WORD (CGObjPC::*PFN_PC_STORAGE_OP)(STORAGE_UPDATE* pUpdate);

// The table (defined below, after the handlers).
extern PFN_PC_STORAGE_OP g_apfnPCStorageOp[0x36];

namespace
{

// The empty static object (0xCD3B54, right before the table) whose constructor fills the table
// (CGObjPC::InitStorageOpTable 0x50CE80, reached from the dynamic initializer 0xACBC20; it
// returns the object). The operations 0x0E, 0x0F, 0x15, 0x16, 0x19, 0x1C, 0x22, 0x25, 0x26,
// 0x29 and 0x2C .. 0x35 keep a null handler (StorageOperation refuses 0x0E / 0x0F / 0x15 /
// 0x16 / 0x22 before the call, the others as out of range). The order of the stores is the
// original's.
struct PC_STORAGE_OP_TABLE_INIT
{
    PC_STORAGE_OP_TABLE_INIT()
    {
        g_apfnPCStorageOp[0x00] = &CGObjPC::StorageOp_MoveItem;
        g_apfnPCStorageOp[0x01] = &CGObjPC::StorageOp_ChestMoveItem;
        g_apfnPCStorageOp[0x02] = &CGObjPC::StorageOp_InventoryToChest;
        g_apfnPCStorageOp[0x03] = &CGObjPC::StorageOp_ChestToInventory;
        g_apfnPCStorageOp[0x04] = &CGObjPC::StorageOp_TradeAddItem;
        g_apfnPCStorageOp[0x05] = &CGObjPC::StorageOp_TradeRemoveItem;
        g_apfnPCStorageOp[0x06] = &CGObjPC::StorageOp_PickItem;
        g_apfnPCStorageOp[0x07] = &CGObjPC::StorageOp_DropItem;
        g_apfnPCStorageOp[0x08] = &CGObjPC::StorageOp_BuyItem;
        g_apfnPCStorageOp[0x18] = &CGObjPC::StorageOp_BuySilkmallItem;
        g_apfnPCStorageOp[0x09] = &CGObjPC::StorageOp_SellItem;
        g_apfnPCStorageOp[0x0A] = &CGObjPC::StorageOp_DropGold;
        g_apfnPCStorageOp[0x0B] = &CGObjPC::StorageOp_ChestGold;
        g_apfnPCStorageOp[0x0C] = &CGObjPC::StorageOp_ChestGold;
        g_apfnPCStorageOp[0x0D] = &CGObjPC::StorageOp_TradeSetGold;
        g_apfnPCStorageOp[0x10] = &CGObjPC::StorageOp_MoveItem;
        g_apfnPCStorageOp[0x11] = &CGObjPC::StorageOp_PickItem;
        g_apfnPCStorageOp[0x12] = &CGObjPC::StorageOp_DropItem;
        g_apfnPCStorageOp[0x13] = &CGObjPC::StorageOp_BuyItem;
        g_apfnPCStorageOp[0x14] = &CGObjPC::StorageOp_SellItem;
        g_apfnPCStorageOp[0x17] = &CGObjPC::StorageOp_DropItem;
        g_apfnPCStorageOp[0x1A] = &CGObjPC::StorageOp_MoveAlliedStorage;
        g_apfnPCStorageOp[0x1B] = &CGObjPC::StorageOp_MoveAlliedStorage;
        g_apfnPCStorageOp[0x20] = &CGObjPC::StorageOp_GuildChestGold;
        g_apfnPCStorageOp[0x21] = &CGObjPC::StorageOp_GuildChestGold;
        g_apfnPCStorageOp[0x1E] = &CGObjPC::StorageOp_InventoryToGuildChest;
        g_apfnPCStorageOp[0x1F] = &CGObjPC::StorageOp_GuildChestToInventory;
        g_apfnPCStorageOp[0x1D] = &CGObjPC::StorageOp_GuildChestMoveItem;
        g_apfnPCStorageOp[0x23] = &CGObjPC::StorageOp_AvatarItem;
        g_apfnPCStorageOp[0x24] = &CGObjPC::StorageOp_AvatarItem;
        g_apfnPCStorageOp[0x27] = &CGObjPC::StorageOp_PushToLinkedStorage;
        g_apfnPCStorageOp[0x28] = &CGObjPC::StorageOp_PopFromLinkedStorage;
        g_apfnPCStorageOp[0x2A] = &CGObjPC::StorageOp_CheckItemData;
        g_apfnPCStorageOp[0x2B] = &CGObjPC::StorageOp_BuyItem;
    }
};

// 0xCD3B54. Defined after the table in the same file, so the table exists when it runs.
PC_STORAGE_OP_TABLE_INIT g_PCStorageOpTableInit;

// sub_59F0E0 (the passive skills after the equipment changed): CGCharSkillBlock::
// ReapplyItemBuffs (GCharSkillBlock.h).
// CGameWorld slot 18 (+0x48): CGameWorld::CheckEquipItem (GameWorld.h).


const WORD MSG_STORAGE_ACK          = 0xB034;

const WORD STORAGE_ERR_INVALID_OP   = 5;

const WORD STORAGE_ERR_DEAD         = 2;

const WORD STORAGE_ERR_POST_FAILED  = 0x1811;

const WORD STORAGE_ERR_BUSY         = 0x1834;

const WORD STORAGE_ERR_DENIED       = 0x180E;

const WORD STORAGE_RESULT_SILENT    = 0x189B;

// The equipment slots before the inventory slots.
const BYTE STORAGE_FIRST_INV_SLOT   = 13;

const BYTE STORAGE_OP_COUNT         = 0x36;

// The inlined tail of STORAGE_UPDATE::Post: a job that fails Init goes back to its pool (slot 3).
template <class T>
WORD PostUpdaterJob(T* pJob, STORAGE_UPDATE* pUpdate)
{
    if (!pJob->Init(pUpdate))
    {
        pJob->ReturnToPool();
        return STORAGE_ERR_POST_FAILED;
    }
    return GameDBJob_Post(pJob, 1) ? 1 : STORAGE_ERR_POST_FAILED;
}

const WORD MSG_TRADE_REQUEST_ACK    = 0xB081;

const WORD MSG_TRADE_CONFIRM_ACK    = 0xB082;

const WORD MSG_TRADE_EXCHANGE_ACK   = 0xB083;

const WORD MSG_TRADE_CANCEL_ACK     = 0xB084;

const WORD TRADE_ERROR_CANNOT       = 0x181D;

const WORD TRADE_ERROR_CANCELLED    = 0x182C;

const WORD TRADE_ERROR_STALL        = 0x1833;

const WORD TRADE_ERROR_BLOCKED      = 0x185F;

// The job block of the trade, the trade distance.
const DWORD QB_BLOCK_TRADE          = 0x100;

const float TRADE_MAX_DISTANCE      = 320.0f;

typedef std::map<DWORD, const BYTE*> RefByIDMap;


inline const std::string& RefParam_Value(const BYTE* pParam)
{
    return *(const std::string*)(pParam + 0x3C);
}

inline const std::string& RefParam_Type(const BYTE* pParam)
{
    return *(const std::string*)(pParam + 0x58);
}

// CompareStringA(0x400, 0) == CSTR_EQUAL, the length of psz2 taken first.
inline BOOL IsSameString(const char* psz1, const char* psz2)
{
    int n2 = lstrlenA(psz2);
    int n1 = lstrlenA(psz1);
    return CompareStringA(0x400, 0, psz1, n1, psz2, n2) == CSTR_EQUAL;
}

const WORD MSG_CALL_USER_NPC_ACK    = 0xB518;

const WORD MSG_PARTY_CALL_ACK       = 0xB519;

const WORD MSG_PARTY_CALL_MEMBER_ACK = 0xB51A;

const WORD MSG_RETURN_SAVED_ACK     = 0xB51D;

const WORD CALL_ERROR_FAILED        = 2;

const WORD CALL_ERROR_INVALID       = 3;

const WORD CALL_ERROR_CART          = 0x1C10;

const WORD CALL_ERROR_NO_PARTY      = 0x1C33;

const WORD CALL_ERROR_NOT_MASTER    = 0x1C34;

const WORD CALL_ERROR_SAME_WORLD    = 0x1C35;

const WORD CALL_ERROR_DEAD          = 0x1C36;

const BYTE NPC_INTERACTION_CALL_A   = 38;

const BYTE NPC_INTERACTION_CALL_B   = 39;

const BYTE NPC_INTERACTION_RETURN   = 41;

// The kind of the 0x7C00 transaction of the party call and the range it carries.
const WORD TRANSACTION_PARTY_CALL   = 0x7D1B;

const float PARTY_CALL_RANGE        = 15.0f;

// The block of the player's own requests (slot 145).
const DWORD QB_BLOCK_RETURN         = 0x20000;

inline DWORD PartyMember_GetJID(const void* pMember)
{
    return *(const DWORD*)((const BYTE*)pMember + 0x04);
}

inline DWORD PartyMember_GetWorldLayer(const void* pMember)
{
    return *(const DWORD*)((const BYTE*)pMember + 0x58);
}

inline BOOL NPC_HasInteraction(CGObjChar* pNPC, BYTE byKind)
{
    const std::set<BYTE>& setInteraction = pNPC->m_setInteractionPerGObj;
    return setInteraction.find(byKind) != setInteraction.end();
}

}  // namespace

// The answer of a trade step; a result that ends the trade closes it.
void CGObjPC::FinishTradeStep(CMsg* pMsg, WORD wAck, WORD wResult)
{
    if (wResult == 1)
        SendOk(this, wAck);
    else
        SendRefused(this, pMsg, wAck, wResult);
    if (CGObjPC::IsTradeCloseError(wResult) == 1)
        GetSingleton_CTradeMgr()->CloseTradeSession(m_dwGameID, m_dwTradeID, wResult);
}

// The NPC of the request's DWORD as a target of the player (filter 0x146) that is an NPC and
// offers the interaction.
BOOL CGObjPC::FindCallNPC(CMsg* pMsg, BYTE byInteraction)
{
    DWORD dwTargetID;
    *pMsg >> dwTargetID;
    CGObjChar* pNPC = NULL;
    if (FindTarget(dwTargetID, &pNPC, TARGET_FILTER_NPC) != 1 || !pNPC->IsNPCNPC())
        return FALSE;
    return NPC_HasInteraction(pNPC, byInteraction);
}

namespace
{

const WORD MSG_SELECT_ACK           = 0xB045;

const WORD SELECT_ERR_TARGET        = 3;

// The abnormal state whose caster may not be selected (status 9, mask 0x200).
const int  SELECT_BLOCKING_STATUS   = 9;

const int  EVENT_KIND_PC            = 0;

const int  EVENT_RESURRECT          = 29;

// The maximum level that may resurrect at the place of death (option 2).
const BYTE RESURRECT_MAX_LEVEL      = 10;

void SendSelectError(CGObjPC* pPC, CMsg* pMsg)
{
    pMsg->SkipRemaining();
    pPC->SendError(MSG_SELECT_ACK, SELECT_ERR_TARGET);
}

// The common tail of both resurrections: back to town with 40% of the maximum HP / MP (the
// float products are truncated).
void ResurrectWithRecovery(CGObjPC* pPC)
{
    pPC->ReturnToTown(1);
    int nHP = (int)(pPC->GetParam(3) * 0.4000000059604645);
    int nMP = (int)(pPC->GetParam(4) * 0.4000000059604645);
    pPC->Recover(nHP, nMP, 8);
}

const WORD MSG_BERSERK_ACK          = 0xB0A7;

const WORD MSG_SKILL_RESTORE_ACK    = 0xB202;

const WORD MSG_SKILL_RESTORE2_ACK   = 0xB203;

// The result of the skill block that posted the skill job (no answer here).
const WORD SKILL_RESULT_POSTED      = 0x7800;

// The body modes of slot 64.
const BYTE BODY_MODE_1              = 1;

const BYTE BODY_MODE_BERSERK        = 2;

const BYTE BODY_MODE_3              = 3;

const BYTE BODY_MODE_4              = 4;

const BYTE BODY_MODE_6              = 6;

const BYTE BODY_MODE_7              = 7;

// The berserk gauge needed (RemainHwanCount) and the parameters of the berserk time.
const BYTE BERSERK_GAUGE_FULL       = 5;

const WORD PARAM_BERSERK_TIME       = 60;

const WORD PARAM_BERSERK_TIME_BONUS = 195;

// The kinds of the restoration items for the skill block.
const int SKILL_RESTORE_KIND_QSP    = 3;

const int SKILL_RESTORE_KIND_MALL   = 6;

// The notice bit of slot 323 after a skill change.
const DWORD NOTIFY_SKILLS           = 0x20;

// CompareStringA with the flags of the restoration item checks (the item code name first).
inline BOOL CodeNameEquals(const char* pszCode, const char* pszName)
{
    int nLenName = lstrlenA(pszName);
    int nLenCode = lstrlenA(pszCode);
    return CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszCode, nLenCode,
                          pszName, nLenName) == CSTR_EQUAL;
}

// The kind of a restoration item for the skill block: 3 for the QSP potion, 6 for the skill
// restoration potion of the item mall and the quest item, 0 for other items.
int GetRestoreKind(const char* pszCode)
{
    if (CodeNameEquals(pszCode, "ITEM_QSP_ALL_POTION_1_01"))
        return SKILL_RESTORE_KIND_QSP;
    if (CodeNameEquals(pszCode, "ITEM_MALL_SKILL_RESTORATION_POTION") ||
        CodeNameEquals(pszCode, "ITEM_QNO_RM_OLDWOMAN_2_02"))
        return SKILL_RESTORE_KIND_MALL;
    return 0;
}

// The code name of a reference object (std::string +0x10).
inline const char* RefObj_GetCodeName(const BYTE* pRef)
{
    return ((const std::string*)(pRef + 0x10))->c_str();
}

// The answer {2, error} of a refused restoration.
void SendRestoreError(CGObjPC* pPC, WORD wOpcode, WORD wError)
{
    CMsg* pAck = pPC->AllocMsgForPeer(wOpcode);
    BYTE byResult = 2;
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&wError, 2);
    pPC->SendMsgToPeer(pAck);
}

// The type of the skill the skill block runs (+0x1F0 -> +0x18 -> +8 -> the reference skill
// +0x4A4 -> DWORD), 0 without one.
DWORD SkillBlock_GetRunningSkillType(CGCharSkillBlock* pBlock)
{
    BYTE* pRunning = (BYTE*)pBlock->m_pTransformBuff;
    if (!pRunning)
        return 0;
    BYTE* pSkill = *(BYTE**)(pRunning + 0x18);
    if (!pSkill)
        return 0;
    BYTE* pRef = *(BYTE**)(pSkill + 8);
    return **(DWORD**)(pRef + 0x4A4);
}

inline CInstancePC* PCRecord(CGObjPC* pPC)
{
    return (CInstancePC*)pPC->m_pRecord;
}

const WORD MSG_OPEN_MARKET_SEARCH_END_ACK   = 0xB507;

const WORD OPEN_MARKET_ERROR_STATE          = 0x7016;

// State byte 6 of the state block: 9 while the player searches the open market.
const BYTE PC_STATE_OPEN_MARKET_SEARCH      = 9;

const BYTE PC_STATE_NONE                    = 0;

const WORD MSG_FORTRESS_TELEPORT_ACK    = 0xB05D;

const WORD MSG_SIEGE_NPC_ACK            = 0xB05E;

const WORD SIEGE_ERROR_INTERACTION      = 3;

const WORD SIEGE_ERROR_KIND             = 5;

const WORD FORTRESS_ERROR_STRUCT        = 2;

const WORD FORTRESS_ERROR_FORTRESS      = 3;

const WORD FORTRESS_ERROR_TIMED_JOB     = 0x7C08;

const WORD FORTRESS_ERROR_WORLD         = 0x7C09;

// The timed job of the fortress teleport: TIMED_JOB_PENALTY, ID 5, 600 seconds.
const DWORD TIMED_JOB_FORTRESS_TELEPORT = 5;

const DWORD FORTRESS_TELEPORT_TIME      = 600;

// The kinds the jump table of sub_519E60 handles outside the job table.
const BYTE SIEGE_KIND_CHECK_ONLY        = 9;

const BYTE SIEGE_KIND_BY_ID_A           = 22;

const BYTE SIEGE_KIND_BY_ID_B           = 23;

const BYTE SIEGE_KIND_COUNT             = 33;

// One case of the jump table: the interaction the NPC must offer and the job.
struct SIEGE_NPC_CASE
{
    BYTE            byInteraction;
    SIEGE_NPC_JOB   pfnJob;
};

const SIEGE_NPC_CASE s_aSiegeCase[SIEGE_KIND_COUNT] =
{
    { 23, &CSiegeFortressMgr::Sub62F4E0 },     // 0
    { 23, &CSiegeFortressMgr::Sub62F640 },     // 1
    { 23, &CSiegeFortressMgr::Sub62F7C0 },     // 2
    { 23, &CSiegeFortressMgr::Sub632020 },     // 3
    { 23, &CSiegeFortressMgr::Sub632100 },     // 4
    { 23, &CSiegeFortressMgr::Sub6322A0 },     // 5
    { 24, &CSiegeFortressMgr::Sub633610 },     // 6
    { 24, &CSiegeFortressMgr::Sub633910 },     // 7
    { 24, &CSiegeFortressMgr::Sub633C40 },     // 8
    { 25, NULL },                           // 9 (the interaction test only)
    { 25, &CSiegeFortressMgr::Sub6341B0 },     // 10
    { 25, &CSiegeFortressMgr::Sub634350 },     // 11
    { 25, &CSiegeFortressMgr::Sub634950 },     // 12
    { 26, &CSiegeFortressMgr::Sub6324A0 },     // 13
    { 26, &CSiegeFortressMgr::Sub632660 },     // 14
    { 26, &CSiegeFortressMgr::Sub632E50 },     // 15
    { 26, &CSiegeFortressMgr::Sub633170 },     // 16
    { 27, &CSiegeFortressMgr::Sub632580 },     // 17
    { 27, &CSiegeFortressMgr::Sub632A50 },     // 18
    { 27, &CSiegeFortressMgr::Sub632FE0 },     // 19
    { 27, &CSiegeFortressMgr::Sub6333C0 },     // 20
    { 31, &CSiegeFortressMgr::Sub634C90 },     // 21
    { 0, NULL },                            // 22 (by game ID)
    { 0, NULL },                            // 23 (by game ID)
    { 25, &CSiegeFortressMgr::Sub634850 },     // 24
    { 23, &CSiegeFortressMgr::Sub62F940 },     // 25
    { 23, &CSiegeFortressMgr::Sub62FA80 },     // 26
    { 23, &CSiegeFortressMgr::Sub62FD50 },     // 27
    { 23, &CSiegeFortressMgr::Sub62FE70 },     // 28
    { 23, &CSiegeFortressMgr::Sub6301A0 },     // 29
    { 23, &CSiegeFortressMgr::Sub630450 },     // 30
    { 23, &CSiegeFortressMgr::Sub630760 },     // 31
    { 40, &CSiegeFortressMgr::Sub630AC0 },     // 32
};

inline CSiegeFortressMgr* AssertedSiegeMgr()
{
    if (!g_pSiegeFortressMgr)
        BSAssertFail();
    return g_pSiegeFortressMgr;
}

const WORD MSG_STR_POINT_ACK        = 0xB050;

const WORD MSG_INT_POINT_ACK        = 0xB051;

const WORD STAT_POINT_ERR_NONE_LEFT = 0x7406;

// The parameter keeper entries of the two stats.
const int  PARAM_STRENGTH           = 1;

const int  PARAM_INTELLECT          = 2;

// The common body of both requests: one point into the stat, the log (operation 24 / 25 with
// the new stat and the points left) and {1}, or {2, 0x7406}; then the backup (0x80).
void InvestOnePoint(CGObjPC* pPC, WORD wAck, int nStr, int nInt, BYTE byLogOperation)
{
    CMsg* pAck = pPC->AllocMsgForPeer(wAck);
    BYTE byResult;
    if (pPC->InvestStatPoints(nStr, nInt) == 1)
    {
        CInstancePC* pRecord = PCRecord(pPC);
        WORD wStat = nStr ? (WORD)pRecord->Strength : (WORD)pRecord->Intellect;
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, byLogOperation, wStat,
                                            (WORD)pRecord->RemainStatPoint);
        byResult = 1;
        pAck->WriteBytes(&byResult, 1);
    }
    else
    {
        WORD wError = STAT_POINT_ERR_NONE_LEFT;
        byResult = 2;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&wError, 2);
    }
    pPC->SendMsgToPeer(pAck);
    pPC->BackupData(0x80, 0);
}

const WORD MSG_TELEPORT_ANSWER = 0xB05A;

// The kinds of the request.
enum
{
    TELEPORT_KIND_TOWN      = 1,
    TELEPORT_KIND_LINK      = 2,
    TELEPORT_KIND_SPAWN     = 3,
    TELEPORT_KIND_RETURN    = 5
};

// The errors of the answer.
const WORD TELEPORT_ERROR_INVALID           = 2;

const WORD TELEPORT_ERROR_FAILED            = 3;

const WORD TELEPORT_ERROR_NO_GOLD           = 0x1C07;

const WORD TELEPORT_ERROR_UNKNOWN_KIND      = 0x1C0F;

const WORD TELEPORT_ERROR_HAS_CART          = 0x1C10;

const WORD TELEPORT_ERROR_TELEPORTING       = 0x1C14;

const WORD TELEPORT_ERROR_NO_RETURN_POINT   = 0x1C21;

const WORD TELEPORT_ERROR_WORLD_REFUSED     = 0x1C31;

// The interaction filters of the target (a NPC of the NPC kind / another object).
const DWORD TELEPORT_FILTER_NPCNPC = 0x146;

const DWORD TELEPORT_FILTER_OTHER = 0x30;

const BYTE TELEPORT_FREE_LEVEL = 20;

const BYTE TELEPORT_FREE_LEVEL2 = 10;

// The inventory slot of the job suit; the move mode of a teleport.
const int INVENTORY_SLOT_JOB_SUIT = 8;

// ---------------------------------------------------------------------------------------------
// Part 42: the restrictions of a link, the relayed teleport request and the teleport cancel


// The restrictions of a teleport link (RefTeleLinkRestrict::Restrict).
enum
{
    LINK_RESTRICT_LEVEL         = 1,    // Data1 .. Data2 the level range
    LINK_RESTRICT_NO_CART       = 2,
    LINK_RESTRICT_STATE         = 3,    // Data1 the refused bits of the state byte +0x0C
    LINK_RESTRICT_HAS_ITEM      = 4,    // Data1 the reference object of the item
    LINK_RESTRICT_TAKE_ITEM     = 5,    // the same, the item is taken
    LINK_RESTRICT_NO_JOB        = 6,    // Data1 / Data2 must be 0
    LINK_RESTRICT_JOB_SUIT_CART = 7
};

const WORD LINK_ERROR_LEVEL         = 0x1C15;

const WORD LINK_ERROR_STATE         = 0x1C19;

const WORD LINK_ERROR_NO_ITEM       = 0x1C23;

const WORD LINK_ERROR_JOB           = 0x1C24;

// The first inventory slot after the equipment.
const int INVENTORY_FIRST_BAG_SLOT  = 13;

const WORD MSG_TELEPORT_CANCEL_ANSWER = 0xB05B;

// The relayed teleport request to the shard manager and its kind.
const WORD MSG_SM_TELEPORT_RELAY    = 0x7CE6;

const BYTE SM_TELEPORT_RELAY_KIND   = 4;

inline BOOL TypeID_Is(WORD wTypeID, BOOL bBit1, int nTID1, int nTID2, int nTID3, int nTID4)
{
    if (((wTypeID & 2) != 0) != (bBit1 != FALSE))
        return FALSE;
    if (((wTypeID >> 2) & 7) != nTID1)
        return FALSE;
    if (nTID2 >= 0 && ((wTypeID >> 5) & 3) != nTID2)
        return FALSE;
    if (nTID3 >= 0 && ((wTypeID >> 7) & 0xF) != nTID3)
        return FALSE;
    if (nTID4 >= 0 && (wTypeID >> 11) != nTID4)
        return FALSE;
    return TRUE;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// The TypeID tests (0x488DB0 .. 0x489440): bit 1, TypeID1 .. 4 (-1: any)

#define GOBJ_TYPEID_TEST(Name, bBit1, nTID1, nTID2, nTID3, nTID4)                           \
    BOOL Name(const WORD* pwTypeID)                                                         \
    {                                                                                       \
        return TypeID_Is(*pwTypeID, bBit1, nTID1, nTID2, nTID3, nTID4);                     \
    }

namespace
{

// The messages of the network engine (vf18 / vf19 of 0xC8258C).
inline CMsg* PC_AllocNetMsg()
{
    return g_pBSNet->AllocMsg(FALSE);
}

const WORD MSG_REPAIR_REQ           = 0x703E;

const WORD MSG_REPAIR_ALL_REQ       = 0x703F;

const WORD MSG_REPAIR_ACK           = 0xB03E;

const WORD MSG_REPAIR_ALL_ACK       = 0xB03F;

const WORD MSG_DESIGNATE_ACK        = 0xB059;

// The target filters of CGObjChar::FindTarget.
const DWORD TARGET_FILTER_REPAIR    = 70;

const DWORD TARGET_FILTER_DESIGNATE = 48;

// The teleport flag of the reference object that lets the NPC designate the return point.
const BYTE TELEPORT_FLAG_DESIGNATE  = 7;

// The log operation of the repair costs.
const BYTE LOG_OP_REPAIR            = 0x50;

// The 0x703F handler of the original is a stub that answers 5 (its code is shared with
// CAIState_HOMING::vf01, 0x53E0F0).
inline WORD RepairAllStub()
{
    return 5;
}

const WORD MSG_FREE_BATTLE_ACK          = 0xB516;

const WORD MSG_FREE_BATTLE_STATE        = 0x3041;

const WORD FREE_BATTLE_ERROR_JOIN       = 0x8006;

const WORD FREE_BATTLE_ERROR_JOB_SUIT   = 0x8007;

const WORD FREE_BATTLE_ERROR_LEAVE      = 0x8008;

const WORD FREE_BATTLE_ERROR_STATE      = 0x800A;

const BYTE FREE_BATTLE_MAX_TEAM         = 5;

}  // namespace

// sub_51BA30 (team in al, player in ecx, current team pushed): the refusal of the request.
void CGObjPC::RefuseFreeBattle(BYTE byTeam, BYTE byCurrentTeam)
{
    if (byCurrentTeam)
    {
        if (!byTeam)
        {
            SendError(MSG_FREE_BATTLE_ACK, FREE_BATTLE_ERROR_LEAVE);
            return;
        }
    }
    else if (byTeam)
    {
        SendError(MSG_FREE_BATTLE_ACK, FREE_BATTLE_ERROR_JOIN);
        return;
    }
    SendError(MSG_FREE_BATTLE_ACK, FREE_BATTLE_ERROR_STATE);
}

// sub_51BA00 (player in eax): the player wears a job suit.
BOOL CGObjPC::WearsJobSuit()
{
    CGItem* pItem = m_Inventory.GetItem(INVENTORY_SLOT_JOB_SUIT);
    return pItem && pItem->IsJobSuit();
}

// sub_51DC70 / sub_51DC30 (TypeID_Is3_3_12_1to3 / TypeID_Is3_3_1_8): GObj.h.
// Provided by GS59: sub_580380 (__stdcall): the use of the item raises the item event of the
// quests of the player; TRUE when a quest took it.

namespace
{

// DB_AddFlagEventParticipant (0x6480E0): CFlagWorldManager::AddEventParticipant (FlagWorld.h).
// The cool times of the block +0x1F40 (sub_64C040, sub_64C320): PC_BLOCK_1F40 (CoolTime.h).


const WORD MSG_USE_ITEM_ACK         = 0xB04C;

const WORD MSG_USE_ITEM_REGION      = 0x305C;

// The inventory slots an item may be used from (13 .. 111).
const BYTE USE_ITEM_FIRST_SLOT      = 13;

const BYTE USE_ITEM_SLOT_RANGE      = 0x62;

// The events of the player's event handlers fired around the use (kind 0 before, kind 2 after).
const int  EVENT_USE_ITEM           = 12;

// The query block of slot 145 that refuses the use.
const DWORD QB_USE_ITEM             = 8;

// The log operation of a used cash item.
const BYTE LOG_OP_USE_ITEM          = 0x10;

// RefObjCommon::SpecialFlag1 bits: 2 flag event item, 1 needs an owner.
const DWORD SPECIAL_FLAG_FLAG_EVENT = 2;

const DWORD SPECIAL_FLAG_OWNED      = 1;

const DWORD USE_ITEM_ERR_SLOT       = 0x1806;

const DWORD USE_ITEM_ERR_NO_ITEM    = 0x1809;

const DWORD USE_ITEM_ERR_COUNT      = 0x1814;

const DWORD USE_ITEM_ERR_DELETE     = 0x1811;

const DWORD USE_ITEM_ERR_STATE      = 0x1835;

const DWORD USE_ITEM_ERR_RENT       = 0x183D;

const DWORD USE_ITEM_ERR_CANT_USE   = 0x183E;

const DWORD USE_ITEM_ERR_COOL_TIME  = 0x185B;

const DWORD USE_ITEM_ERR_BLOCKED    = 0x185F;

const DWORD USE_ITEM_ERR_LIFE       = 0x1889;

const DWORD USE_ITEM_ERR_GUILD      = 0x18CB;

const DWORD USE_ITEM_ERR_SIEGE      = 0x18F3;

// The common error tail (loc_511150): the rest of the request is skipped and {2, WORD error}
// answered; a broken stack count or a failed delete disconnects the player.
void SendUseItemError(CGObjPC* pPC, CMsg* pMsg, DWORD dwResult)
{
    pMsg->SkipRemaining();
    CMsg* pAck = pPC->AllocMsgForPeer(MSG_USE_ITEM_ACK);
    BYTE byFlag = 2;
    pAck->WriteBytes(&byFlag, 1);
    pAck->WriteBytes(&dwResult, 2);
    pPC->SendMsgToPeer(pAck);
    WORD wResult = (WORD)dwResult;
    if (wResult == USE_ITEM_ERR_COUNT || wResult == USE_ITEM_ERR_DELETE)
    {
        LogPrintf(0x1000000, "PC::UseItem error occurred!! [error_code: %d]", wResult);
        pPC->Disconnect(4);
    }
}

// The use event with the player and the item; TRUE when a handler took it (3).
BOOL FireUseItemEvent(CGObjPC* pPC, int nKind, CGItem* pItem)
{
    CGameEventArg arg;
    arg.WriteDWORD((DWORD)pPC);
    arg.WriteDWORD((DWORD)pItem);
    return pPC->m_EventHandlers.Fire(nKind, EVENT_USE_ITEM, &arg) == 3;
}

}  // namespace

BOOL CGObjChar::HasInteraction(BYTE byKind)
{
    if (!byKind)
        BSAssertFail();
    return m_setInteractionPerGObj.find(byKind) != m_setInteractionPerGObj.end();
}

void PC_QUEST_DATA_HEAD::StoreQuestData()
{
    CInstanceQuest* pRecord = this->pRecord;
    pRecord->SetColumn(&InstanceQuestData::QuestData1, nQuestData1);
    pRecord = this->pRecord;
    pRecord->SetColumn(&InstanceQuestData::QuestData2, nQuestData2);
}

PFN_PC_MSG_HANDLER g_apfnPCMsgHandler[0x800];

// The index of the last message slot 376 of a player dispatched (word_D6DE18).
WORD g_wLastPCMsgIndex;

C_ASSERT(sizeof(PFN_PC_MSG_HANDLER) == 8);

// The message goes to the suspected user log first (the NULL test does not guard the opcode
// read); opcodes with bit 0x800 go to CGObjChar's dispatch (0x50EF60 is its thunk).
int CGObjPC::DispatchMsg(CMsg* pMsg)
{
    if (pMsg)
        GetSingleton_CSuspectUserManager()->LogMsg(this, pMsg);
    WORD wOpcode = pMsg->GetOpcode();
    WORD wIndex = wOpcode & 0x7FF;
    g_wLastPCMsgIndex = wIndex;
    if ((wOpcode & 0xFFF) != wIndex)
        return DefaultMsgHandler(pMsg);
    return (this->*g_apfnPCMsgHandler[wIndex])(pMsg);
}

namespace
{

// The answers of the requests below.
const WORD MSG_LOGOUT_CANCEL_ACK            = 0xB006;

const WORD MSG_PARTY_MATCHING_REGISTER_ACK  = 0xB069;

const WORD MSG_PARTY_MATCHING_CHANGE_ACK    = 0xB06A;

const WORD MSG_PARTY_MATCHING_DELETE_ACK    = 0xB06B;

const WORD MSG_CAMP_BOARD_REGISTER_ACK      = 0xB47A;

const WORD MSG_CAMP_BOARD_CHANGE_ACK        = 0xB47B;

const WORD MSG_CAMP_BOARD_REMOVE_ACK        = 0xB47C;

const WORD MSG_GUILD_LEAVE_ALLIANCE_ACK     = 0xB0FC;

const WORD GUILD_ERROR_SIEGE_B0FC           = 0x4C76;

const WORD MSG_GUILD_WAR_HOSTILE_ACK        = 0xB112;

const WORD MSG_GUILD_VOTE_CANDIDATES_ACK    = 0xB106;

const WORD MSG_RELEASE_MERCENARIES_ACK      = 0xB25A;

const WORD MSG_FMARKET_CLOSE_ACK            = 0xB0B2;

const WORD MSG_FMARKET_BUY_ACK              = 0xB0B4;

const WORD MSG_MEMO_LIST_ACK                = 0xB30B;

}  // namespace

// sub_50EF60 (j_CGObjChar::vf376): the default entry of every message table slot and the
// dispatch of the opcodes with bit 0x800: the character's dispatch, called directly (not through
// the vftable).
int CGObjPC::DefaultMsgHandler(CMsg* pMsg)
{
    return CGObjChar::DispatchMsg(pMsg);
}

// ---------------------------------------------------------------------------------------------
// The requests only the message table reaches (IDA made no functions of them: the table filler
// 0x50D0C0 is their only reference).

// sub_50F130 (__thiscall player): the logout countdown is cancelled (0xB006 {1}); a player that
// is not logging out (state block +0x11 != 4) gets {2, 0}.
void CGObjPC::OnLogoutCancelReq(CMsg* /*pMsg*/)
{
    if (m_pLifeState[0x11] != 4)
    {
        SendError(MSG_LOGOUT_CANCEL_ACK, 0);
        return;
    }
    SetStateByte11(1);
    m_adw2018[5] = 0;
    CMsg* pAns = AllocMsgForPeer(MSG_LOGOUT_CANCEL_ACK);
    BYTE byResult = 1;
    pAns->WriteBytes(&byResult, 1);
    SendMsgToPeer(pAns);
}

// sub_514530 (__thiscall player): a player in a party leaves it (mode 2). The JID goes to
// nullsub_1 (0x66B100) first.
void CGObjPC::OnPartyLeaveReq(CMsg* /*pMsg*/)
{
    if (!m_pParty)
        return;
    GetJID();
    LeaveParty(2);
}

// sub_514750 (__thiscall player): the party matching entry of the player is registered
// (0xB069 on a refusal); a caller that is not a player is logged first.
void CGObjPC::OnPartyMatchingRegisterReq(CMsg* pMsg)
{
    if (!IsPC())
        LogPrintf(0x2000001, "OnRegisterPartyReq:: Is not a PC[%s] ", GetCodeName());
    GetSingleton_CPartyManager();
    WORD wResult = CPartyManager::RequestMatchingRegister(this, pMsg);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_PARTY_MATCHING_REGISTER_ACK, wResult);
}

// sub_5147C0 (__thiscall player): the party matching entry changes (0xB06A on a refusal).
void CGObjPC::OnPartyMatchingChangeReq(CMsg* pMsg)
{
    GetSingleton_CPartyManager();
    WORD wResult = CPartyManager::RequestMatchingChange(this, pMsg);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_PARTY_MATCHING_CHANGE_ACK, wResult);
}

// sub_514810 (__thiscall player): the party matching entry is deleted (0xB06B on a refusal).
void CGObjPC::OnPartyMatchingDeleteReq(CMsg* pMsg)
{
    GetSingleton_CPartyManager();
    WORD wResult = CPartyManager::RequestMatchingDelete(this, pMsg);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_PARTY_MATCHING_DELETE_ACK, wResult);
}

// sub_514AF0 (player in ecx): a player without a party leaves the matching state (state block
// +7 == 4 back to 0, the matching ID cleared). No answer.
void CGObjPC::OnPartyMatchingCancelReq(CMsg* /*pMsg*/)
{
    if (GetPartyID())
        return;
    if (m_pLifeState[7] != 4)
        return;
    m_pLifeState[7] = 0;
    if (m_dwPartyMatchingID)
        m_dwPartyMatchingID = 0;
}

// sub_519B80 (__thiscall player): the recruit board entry of the camp is registered (0xB47A on
// a refusal).
void CGObjPC::OnCampBoardRegisterReq(CMsg* pMsg)
{
    AssertCampManager();
    WORD wResult = CTrainingCampManager::RegisterBoardEntry(this, pMsg);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_CAMP_BOARD_REGISTER_ACK, wResult);
}

// sub_519BD0 (__thiscall player): the recruit board entry changes (0xB47B on a refusal).
void CGObjPC::OnCampBoardChangeReq(CMsg* pMsg)
{
    AssertCampManager();
    WORD wResult = CTrainingCampManager::ChangeBoardEntry(this, pMsg);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_CAMP_BOARD_CHANGE_ACK, wResult);
}

// sub_519C20 (__thiscall player): the recruit board entry is removed (0xB47C on a refusal).
void CGObjPC::OnCampBoardRemoveReq(CMsg* pMsg)
{
    AssertCampManager();
    WORD wResult = CTrainingCampManager::RemoveBoardEntry(this, pMsg);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_CAMP_BOARD_REMOVE_ACK, wResult);
}

// sub_519D10 (__thiscall player): the 0x747F request goes to the shard manager (0xBC00 relay).
// BUG(GS-877): the relay carries the opcode of the 0x747E answer (0xB47E), not 0xB47F.
void CGObjPC::OnCampRelayReq(CMsg* pMsg)
{
    GetSingleton_CGame();
    GameMsg_SendBC00(pMsg, MSG_CAMP_B47E_ACK);
}

// sub_51A7B0 (__thiscall player): the participation request of the flag world (no answer
// here).
void CGObjPC::OnFlagWorldParticipationReq(CMsg* /*pMsg*/)
{
    CFlagWorldManager* pMgr = GetSingleton_CFlagWorldManager();
    pMgr->OnParticipationReq(GetJID());
}

// sub_5171D0 (__thiscall player): the guild leaves its alliance (0xB0FC on a refusal; 0x4C76
// while a siege runs and the guild may not change).
void CGObjPC::OnGuildLeaveAllianceReq(CMsg* /*pMsg*/)
{
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        DWORD dwGuildID = GetGuildID();
        if (!GetSingleton_CSiegeFortressMgr()->Sub635470(dwGuildID))
        {
            SendError(MSG_GUILD_LEAVE_ALLIANCE_ACK, GUILD_ERROR_SIEGE_B0FC);
            return;
        }
    }
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestLeaveAlliance(this);
    if (wResult != 1)
        SendError(MSG_GUILD_LEAVE_ALLIANCE_ACK, wResult);
}

// sub_518930 (__thiscall player): {war ID}: the hostile war request (0xB112 on a refusal).
void CGObjPC::OnGuildWarHostileReq(CMsg* pMsg)
{
    DWORD dwWarID;
    *pMsg >> dwWarID;
    WORD wResult = GetSingleton_CGuildManager()->RequestWarHostile(this, dwWarID);
    if (wResult != 1)
        SendError(MSG_GUILD_WAR_HOSTILE_ACK, wResult);
}

// sub_5176D0 (__thiscall player): {vote ID}: the candidates of the vote (0xB106 on a refusal).
void CGObjPC::OnGuildVoteCandidatesReq(CMsg* pMsg)
{
    DWORD dwVoteID;
    *pMsg >> dwVoteID;
    CVoteManager* pVoteMgr = GetSingleton_CVoteManager();
    WORD wResult = pVoteMgr->SendCandidates(dwVoteID, this);
    if (wResult != 1)
        SendError(MSG_GUILD_VOTE_CANDIDATES_ACK, wResult);
}

// sub_517D20 (__thiscall player): the living mercenaries are released (0xB25A on a refusal).
void CGObjPC::OnReleaseMercenariesReq(CMsg* pMsg)
{
    WORD wResult = m_COSManager.ReleaseMercenaries();
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_RELEASE_MERCENARIES_ACK, wResult);
}

// sub_5157F0 (__thiscall player): the answer to the overlapped job of the player (job ID = the
// game ID).
void CGObjPC::OnOverlappedJobResultReq(CMsg* pMsg)
{
    COverlappedJobMgr* pMgr = GetSingleton_COverlappedJobMgr();
    pMgr->OnJobResult(m_dwGameID, pMsg);
}

// sub_515A60 (__thiscall player): {skill ID}: the skill is learned (the skill block answers).
void CGObjPC::OnLearnSkillReq(CMsg* pMsg)
{
    DWORD dwSkillID;
    *pMsg >> dwSkillID;
    m_SkillBlock.LearnSkill(dwSkillID);
}

// sub_516130 (__thiscall player): the owner closes his stall (0x3C17; 0xB0B2 {1}); a player
// who owns none gets {2, 0x3C2A}.
void CGObjPC::OnFMarketCloseReq(CMsg* pMsg)
{
    if (!IsFMarketOwner())
    {
        SendRefused(this, pMsg, MSG_FMARKET_CLOSE_ACK, FMARKET_ERROR_CLOSED);
        return;
    }
    CloseOwnFMarket(FMARKET_CLOSE_BY_OWNER);
    CMsg* pAns = AllocMsgForPeer(MSG_FMARKET_CLOSE_ACK);
    BYTE byResult = 1;
    pAns->WriteBytes(&byResult, 1);
    SendMsgToPeer(pAns);
}

// sub_516560 (__thiscall player): {slot}: a visitor buys the item of the stall slot (0xB0B4
// on a refusal; 0x3C0F without a stall or for the owner).
void CGObjPC::OnFMarketBuyReq(CMsg* pMsg)
{
    if (!m_pStall || IsFMarketOwner() == 1)
    {
        SendRefused(this, pMsg, MSG_FMARKET_BUY_ACK, FMARKET_ERROR_NOT_IN);
        return;
    }
    BYTE bySlot = pMsg->ReadForwardOnly<BYTE>();
    WORD wResult = m_pStall->SellFMarketItem(bySlot, this);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_FMARKET_BUY_ACK, wResult);
}

// nullsub_4 (0x9BF500, ret 4): the requests 0x700F and 0x70C0 are ignored.
void CGObjPC::OnNoOpReq(CMsg* /*pMsg*/)
{
}

// sub_516780 (__thiscall player): {quest ID} to the quest manager (sub_571A80).
void CGObjPC::OnQuestReqB0D8(CMsg* pMsg)
{
    DWORD dwQuestID;
    *pMsg >> dwQuestID;
    m_QuestManager.RequestB0D8(dwQuestID);
}

// sub_516820 (__thiscall player): {quest ID} to the quest manager (sub_571970).
void CGObjPC::OnQuestReqB0DB(CMsg* pMsg)
{
    DWORD dwQuestID;
    *pMsg >> dwQuestID;
    m_QuestManager.RequestB0DB(dwQuestID);
}

// sub_516960: the 0x700D request is skipped while the shard information has locale 0;
// otherwise it is left unread.
void CGObjPC::OnShardLocaleCheckReq(CMsg* pMsg)
{
    if (!GetSingleton_CMainProcess()->m_ShardInfo.nLocale)
        pMsg->SkipRemaining();
}

// sub_5169A0: the 0x70ED request is skipped (the original has a stack cookie for an unused
// local).
void CGObjPC::OnSkippedReq70ED(CMsg* pMsg)
{
    pMsg->SkipRemaining();
}

// sub_518080 (__thiscall player): the 0x7303 request goes to the shard manager (0xBC00 relay).
// BUG(GS-878): the relay carries the opcode 0xB302 (the answer of 0x7302), not 0xB303.
void CGObjPC::OnMessengerRelayReq(CMsg* pMsg)
{
    GetSingleton_CGame();
    GameMsg_SendBC00(pMsg, MSG_MESSENGER_B302_ACK);
}

// sub_5180F0 (__thiscall player): the memo list of the player (0xB30B on a refusal).
void CGObjPC::OnMemoListReq(CMsg* /*pMsg*/)
{
    GetSingleton_CMessengerMgr();
    WORD wResult = CMessengerMgr::SendMemoList(this);
    if (wResult != 1)
        SendError(MSG_MEMO_LIST_ACK, wResult);
}

// sub_50C140 (__thiscall player): the equipment resolution request runs unless a make-stuff
// job is active (make-stuff block +2 == 1; then the request stays unread).
void CGObjPC::OnResolveEquipCheckedReq(CMsg* pMsg)
{
    if (m_MakeStuff.dw02 != 1)
        OnResolveEquipReq(pMsg);
}

// sub_51B780 / 51B6C0 / 51B6F0 / 51B660 / 51B750 / 51B720 / 51B690 (__thiscall player): the
// open market requests go to COpenMarketMgr with the game ID of the player.
void CGObjPC::OnOpenMarketGoodsDetailReq(CMsg* pMsg)
{
    DWORD dwID = m_dwGameID;
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    g_pOpenMarketMgr->OnGoodsDetailDataReq(dwID, pMsg);
}

void CGObjPC::OnOpenMarketPutonReq(CMsg* pMsg)
{
    DWORD dwID = m_dwGameID;
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    g_pOpenMarketMgr->OnPutonGoodsReq(dwID, pMsg);
}

void CGObjPC::OnOpenMarketPutoutReq(CMsg* pMsg)
{
    DWORD dwID = m_dwGameID;
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    g_pOpenMarketMgr->OnPutoutGoodsReq(dwID, pMsg);
}

void CGObjPC::OnOpenMarketPurchaseReq(CMsg* pMsg)
{
    DWORD dwID = m_dwGameID;
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    g_pOpenMarketMgr->OnPurchaseGoodsReq(dwID, pMsg);
}

void CGObjPC::OnOpenMarketReceiptReq(CMsg* pMsg)
{
    DWORD dwID = m_dwGameID;
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    g_pOpenMarketMgr->OnReceiptReq(dwID, pMsg);
}

void CGObjPC::OnOpenMarketSearchReq(CMsg* pMsg)
{
    DWORD dwID = m_dwGameID;
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    g_pOpenMarketMgr->OnSearchReq(dwID, pMsg);
}

void CGObjPC::OnOpenMarketSelectReq(CMsg* pMsg)
{
    DWORD dwID = m_dwGameID;
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    g_pOpenMarketMgr->OnSelectGoodsReq(dwID, pMsg);
}

// ---------------------------------------------------------------------------------------------
// The message table filler

namespace
{

// The slot of the opcode must still hold the default entry (or be empty) before its handler
// goes in; every handler has this-adjustment 0.
void RegisterPCMsgHandler(WORD wOpcode, PFN_PC_MSG_HANDLER pfnHandler)
{
    PFN_PC_MSG_HANDLER& slot = g_apfnPCMsgHandler[wOpcode & 0x7FF];
    if (slot != &CGObjPC::DefaultMsgHandler && slot != NULL)
        BSAssertFail();
    slot = pfnHandler;
}

// The handlers return void, WORD or int; the dispatch returns whatever eax holds.
#define PC_MSG_HANDLER(opcode, handler) \
    RegisterPCMsgHandler(opcode, reinterpret_cast<PFN_PC_MSG_HANDLER>(&CGObjPC::handler))

// The empty static object 0xCD3B55 (after the storage table's 0xCD3B54) whose constructor fills
// the message table (sub_50D0C0, reached from the dynamic initializer 0xACBC60; it returns the
// object): every slot gets the default entry, then the handlers in the original's order. The
// opcodes 0x703E / 0x703F share the repair handler, 0x700F / 0x70C0 the empty one; 0x702A and
// 0x7034 are virtual (the compiler's vcall thunks 0x51CB20 / 0x51CB30).
struct PC_MSG_TABLE_INIT
{
    PC_MSG_TABLE_INIT()
    {
        for (int i = 0; i < 0x800; ++i)
            g_apfnPCMsgHandler[i] = &CGObjPC::DefaultMsgHandler;
        PC_MSG_HANDLER(0x7005, OnLogoutReq);                             // 0x50EFF0
        PC_MSG_HANDLER(0x7006, OnLogoutCancelReq);                       // 0x50F130
        PC_MSG_HANDLER(0x702A, vf422);                                   // vcall slot 422 0x51CB20
        PC_MSG_HANDLER(0x7034, StorageOperation);                        // vcall slot 386 0x51CB30
        PC_MSG_HANDLER(0x703C, OnChestReq);                              // 0x511910
        PC_MSG_HANDLER(0x7053, OnResurrectReq);                          // 0x50FEE0
        PC_MSG_HANDLER(0x7045, OnWorldSelectReq);                        // 0x50FE50
        PC_MSG_HANDLER(0x70C4, OnSelectTargetOfReq);                     // 0x50FAF0
        PC_MSG_HANDLER(0x7046, OnNPCTalkReq);                            // 0x510250
        PC_MSG_HANDLER(0x704B, OnCloseNPCReq);                           // 0x510660
        PC_MSG_HANDLER(0x704C, OnUseItemReq);                            // 0x510980
        PC_MSG_HANDLER(0x7050, OnStrPointReq);                           // 0x5112F0
        PC_MSG_HANDLER(0x7051, OnIntPointReq);                           // 0x5113B0
        PC_MSG_HANDLER(0x703E, OnRepairReq);                             // 0x513250
        PC_MSG_HANDLER(0x703F, OnRepairReq);                             // 0x513250
        PC_MSG_HANDLER(0x7059, OnDesignateReq);                          // 0x513410
        PC_MSG_HANDLER(0x705A, OnTeleportRelayReq);                      // 0x513590
        PC_MSG_HANDLER(0x7060, OnPartyCreateReq);                        // 0x5143B0
        PC_MSG_HANDLER(0x7061, OnPartyLeaveReq);                         // 0x514530
        PC_MSG_HANDLER(0x7062, OnPartyInviteReq);                        // 0x514560
        PC_MSG_HANDLER(0x7063, OnPartyKickReq);                          // 0x5146D0
        PC_MSG_HANDLER(0x7069, OnPartyMatchingRegisterReq);              // 0x514750
        PC_MSG_HANDLER(0x706A, OnPartyMatchingChangeReq);                // 0x5147C0
        PC_MSG_HANDLER(0x706B, OnPartyMatchingDeleteReq);                // 0x514810
        PC_MSG_HANDLER(0x706C, OnPartyMatchingReqA);                     // 0x514860
        PC_MSG_HANDLER(0x706D, OnPartyMatchingReqB);                     // 0x5148B0
        PC_MSG_HANDLER(0x706E, OnPartyMatchingRelayReq);                 // 0x514900
        PC_MSG_HANDLER(0x706F, OnPartyMatchingCancelReq);                // 0x514AF0
        PC_MSG_HANDLER(0x7470, OnCampCreateReq);                         // 0x518FD0
        PC_MSG_HANDLER(0x7471, OnCampReqB471);                           // 0x519120
        PC_MSG_HANDLER(0x7472, OnCampInviteReq);                         // 0x519230
        PC_MSG_HANDLER(0x7473, OnCampKickReq);                           // 0x5193A0
        PC_MSG_HANDLER(0x7474, OnCampLeaveReq);                          // 0x519510
        PC_MSG_HANDLER(0x7475, OnCampGraduateReq);                       // 0x519600
        PC_MSG_HANDLER(0x7476, OnCampGraduateMemberReq);                 // 0x519770
        PC_MSG_HANDLER(0x7477, OnCampReqB477);                           // 0x519900
        PC_MSG_HANDLER(0x7478, OnCampReqB478);                           // 0x519AD0
        PC_MSG_HANDLER(0x747A, OnCampBoardRegisterReq);                  // 0x519B80
        PC_MSG_HANDLER(0x747B, OnCampBoardChangeReq);                    // 0x519BD0
        PC_MSG_HANDLER(0x747C, OnCampBoardRemoveReq);                    // 0x519C20
        PC_MSG_HANDLER(0x747D, OnCampReqB47D);                           // 0x519C70
        PC_MSG_HANDLER(0x747E, OnCampReqB47E);                           // 0x519CC0
        PC_MSG_HANDLER(0x747F, OnCampRelayReq);                          // 0x519D10
        PC_MSG_HANDLER(0x7483, OnCampBuffNoticeReq);                     // 0x519D40
        PC_MSG_HANDLER(0x74B2, OnFlagWorldParticipationReq);             // 0x51A7B0
        PC_MSG_HANDLER(0x74D3, OnBattleArenaReq);                        // 0x51A7E0
        PC_MSG_HANDLER(0x70F0, OnGuildCreateReq);                        // 0x514CE0
        PC_MSG_HANDLER(0x70F2, OnGuildLeaveReq);                         // 0x515070
        PC_MSG_HANDLER(0x70F3, OnGuildInviteReq);                        // 0x514F10
        PC_MSG_HANDLER(0x70F4, OnGuildKickReq);                          // 0x5151D0
        PC_MSG_HANDLER(0x70F1, OnGuildDisbandReq);                       // 0x515340
        PC_MSG_HANDLER(0x70FA, OnGuildReqB0FA);                          // 0x516DA0
        PC_MSG_HANDLER(0x70F9, OnGuildReqB0F9);                          // 0x516EA0
        PC_MSG_HANDLER(0x7103, OnGuildReqB103);                          // 0x517300
        PC_MSG_HANDLER(0x7104, OnGuildReqB104);                          // 0x5173E0
        PC_MSG_HANDLER(0x70FB, OnGuildReqB0FB);                          // 0x5170B0
        PC_MSG_HANDLER(0x70FC, OnGuildLeaveAllianceReq);                 // 0x5171D0
        PC_MSG_HANDLER(0x70FD, OnGuildReqB0FD);                          // 0x517250
        PC_MSG_HANDLER(0x7110, OnGuildWarReq);                           // 0x518820
        PC_MSG_HANDLER(0x7112, OnGuildWarHostileReq);                    // 0x518930
        PC_MSG_HANDLER(0x7114, OnGuildReqB114);                          // 0x5189A0
        PC_MSG_HANDLER(0x7113, OnGuildReqB113);                          // 0x518A80
        PC_MSG_HANDLER(0x7105, OnGuildReqB105);                          // 0x517600
        PC_MSG_HANDLER(0x7106, OnGuildVoteCandidatesReq);                // 0x5176D0
        PC_MSG_HANDLER(0x7107, OnGuildVoteReq);                          // 0x517730
        PC_MSG_HANDLER(0x7250, OnGuildReqB250);                          // 0x5178B0
        PC_MSG_HANDLER(0x7251, OnGuildReqB251);                          // 0x517980
        PC_MSG_HANDLER(0x7252, OnGuildStorageReq);                       // 0x517A50
        PC_MSG_HANDLER(0x7256, OnGuildReqB256);                          // 0x517B70
        PC_MSG_HANDLER(0x7258, OnGuildReqB258);                          // 0x517CC0
        PC_MSG_HANDLER(0x725A, OnReleaseMercenariesReq);                 // 0x517D20
        PC_MSG_HANDLER(0x7259, OnGuildReqB259);                          // 0x517D60
        PC_MSG_HANDLER(0x70FF, OnGuildReqB0FF);                          // 0x517E30
        PC_MSG_HANDLER(0x7501, OnGuildInfoReq);                          // 0x517E90
        PC_MSG_HANDLER(0x7081, OnTradeReq);                              // 0x5154E0
        PC_MSG_HANDLER(0x7010, OnGMCommandReq);                          // 0x51DE90
        PC_MSG_HANDLER(0x7080, OnOverlappedJobResultReq);                // 0x5157F0
        PC_MSG_HANDLER(0x7082, OnTradeConfirmReq);                       // 0x515820
        PC_MSG_HANDLER(0x7083, OnTradeExchangeReq);                      // 0x5158F0
        PC_MSG_HANDLER(0x7084, OnTradeCancelReq);                        // 0x5159C0
        PC_MSG_HANDLER(0x70A1, OnLearnSkillReq);                         // 0x515A60
        PC_MSG_HANDLER(0x70A2, OnMasteryReq);                            // 0x515AB0
        PC_MSG_HANDLER(0x70A7, OnBerserkReq);                            // 0x515B30
        PC_MSG_HANDLER(0x70B1, OnFMarketOpenReq);                        // 0x515F10
        PC_MSG_HANDLER(0x70B2, OnFMarketCloseReq);                       // 0x516130
        PC_MSG_HANDLER(0x70BA, OnFMarketChangeReq);                      // 0x5161B0
        PC_MSG_HANDLER(0x70B6, OnSkippedReq);                            // 0x516250
        PC_MSG_HANDLER(0x70B3, OnFMarketEnterReq);                       // 0x516270
        PC_MSG_HANDLER(0x70B5, OnFMarketLeaveReq);                       // 0x5164C0
        PC_MSG_HANDLER(0x70B4, OnFMarketBuyReq);                         // 0x516560
        PC_MSG_HANDLER(0x70C0, OnNoOpReq);                               // 0x9BF500
        PC_MSG_HANDLER(0x70C5, OnCOSCommandReq);                         // 0x511DE0
        PC_MSG_HANDLER(0x70C6, OnCOSReleaseReq);                         // 0x511E00
        PC_MSG_HANDLER(0x70C7, OnCOSSellReq);                            // 0x511F40
        PC_MSG_HANDLER(0x70CB, OnMountReq);                              // 0x5119B0
        PC_MSG_HANDLER(0x7116, OnCOSStoreReq);                           // 0x511A60
        PC_MSG_HANDLER(0x7117, OnCOSRenameReq);                          // 0x511BB0
        PC_MSG_HANDLER(0x7420, OnPetOptionReq);                          // 0x511D10
        PC_MSG_HANDLER(0x705B, OnTeleportCancelReq);                     // 0x513EA0
        PC_MSG_HANDLER(0x70D4, OnTalkMenuSelectReq);                     // 0x516670
        PC_MSG_HANDLER(0x70D8, OnQuestReqB0D8);                          // 0x516780
        PC_MSG_HANDLER(0x70D9, OnQuestReq5167D0);                        // 0x5167D0
        PC_MSG_HANDLER(0x70DB, OnQuestReqB0DB);                          // 0x516820
        PC_MSG_HANDLER(0x70EA, OnEventGuideReq);                         // 0x516870
        PC_MSG_HANDLER(0x70E1, OnTrijobJoinReq);                         // 0x5120F0
        PC_MSG_HANDLER(0x70E2, OnTrijobLeaveReq);                        // 0x5122B0
        PC_MSG_HANDLER(0x70E3, OnTrijobNickNameReq);                     // 0x512540
        PC_MSG_HANDLER(0x70E4, OnTrijobRankingReq);                      // 0x512C20
        PC_MSG_HANDLER(0x70E5, OnTrijobRewardReq);                       // 0x512E70
        PC_MSG_HANDLER(0x70E6, OnTrijobOldDataReq);                      // 0x513190
        PC_MSG_HANDLER(0x7118, OnGachaReq);                              // 0x511570
        PC_MSG_HANDLER(0x7119, OnInteraction18Req);                      // 0x5115E0
        PC_MSG_HANDLER(0x702F, RelayRequestB02E);                        // 0x4EE090
        PC_MSG_HANDLER(0x7031, RelayRequestB030);                        // 0x4EE1D0
        PC_MSG_HANDLER(0x715F, OnServiceUseReq);                         // 0x511640
        PC_MSG_HANDLER(0x7160, OnServiceUse2Req);                        // 0x511730
        PC_MSG_HANDLER(0x7121, OnSilkmallShopReq);                       // 0x511800
        PC_MSG_HANDLER(0x7168, OnBuyBackReq);                            // 0x5118A0
        PC_MSG_HANDLER(0x716A, OnSocketReq);                             // 0x506FA0
        PC_MSG_HANDLER(0x700D, OnShardLocaleCheckReq);                   // 0x516960
        PC_MSG_HANDLER(0x70ED, OnSkippedReq70ED);                        // 0x5169A0
        PC_MSG_HANDLER(0x7202, OnSkillRestoreReq);                       // 0x5169D0
        PC_MSG_HANDLER(0x7203, OnSkillRestore2Req);                      // 0x516BB0
        PC_MSG_HANDLER(0x7150, OnReinforceReq);                          // 0x506E20
        PC_MSG_HANDLER(0x7302, OnMessengerReqB302);                      // 0x517F90
        PC_MSG_HANDLER(0x7303, OnMessengerRelayReq);                     // 0x518080
        PC_MSG_HANDLER(0x7304, OnMessengerReqB304);                      // 0x5180B0
        PC_MSG_HANDLER(0x730B, OnMemoListReq);                           // 0x5180F0
        PC_MSG_HANDLER(0x7309, OnMessengerReqB309);                      // 0x518120
        PC_MSG_HANDLER(0x7308, OnMessengerReqB308);                      // 0x518780
        PC_MSG_HANDLER(0x730A, OnMessengerReqB30A);                      // 0x5187D0
        PC_MSG_HANDLER(0x730C, OnGuildMailReq);                          // 0x518330
        PC_MSG_HANDLER(0x7402, OnAutoInvestReq);                         // 0x518B50
        PC_MSG_HANDLER(0x7151, OnStoneEnchantReq);                       // 0x506EE0
        PC_MSG_HANDLER(0x7155, OnMakeStuffReq);                          // 0x50A100
        PC_MSG_HANDLER(0x7157, OnResolveEquipCheckedReq);                // 0x50C140
        PC_MSG_HANDLER(0x74A7, OnAvatarEnchantReq);                      // 0x507910
        PC_MSG_HANDLER(0x74A9, OnBlessAvatarItemReq);                    // 0x5079C0
        PC_MSG_HANDLER(0x7158, OnClientConfigRequest);                   // 0x518C20
        PC_MSG_HANDLER(0x711A, RelayRequest711B);                        // 0x518CD0
        PC_MSG_HANDLER(0x7506, OnOpenMarketGoodsDetailReq);              // 0x51B780
        PC_MSG_HANDLER(0x7507, OnOpenMarketSearchEndReq);                // 0x51B610
        PC_MSG_HANDLER(0x7508, OnOpenMarketPutonReq);                    // 0x51B6C0
        PC_MSG_HANDLER(0x7509, OnOpenMarketPutoutReq);                   // 0x51B6F0
        PC_MSG_HANDLER(0x750A, OnOpenMarketPurchaseReq);                 // 0x51B660
        PC_MSG_HANDLER(0x750B, OnOpenMarketReceiptReq);                  // 0x51B750
        PC_MSG_HANDLER(0x750C, OnOpenMarketSearchReq);                   // 0x51B720
        PC_MSG_HANDLER(0x750E, OnOpenMarketSelectReq);                   // 0x51B690
        PC_MSG_HANDLER(0x700F, OnNoOpReq);                               // 0x9BF500
        PC_MSG_HANDLER(0x730D, OnWhisperBlockReq);                       // 0x518DB0
        PC_MSG_HANDLER(0x705E, OnSiegeNPCReq);                           // 0x519E60
        PC_MSG_HANDLER(0x705D, OnFortressTeleportReq);                   // 0x51A5B0
        PC_MSG_HANDLER(0x74BF, OnServiceEntryReq);                       // 0x51A840
        PC_MSG_HANDLER(0x74D4, OnItemQuotationReq);                      // 0x51A8C0
        PC_MSG_HANDLER(0x74DF, OnAssociationInfoReq);                    // 0x51AD80
        PC_MSG_HANDLER(0x74E0, OnAssociationReputationReq);              // 0x51B240
        PC_MSG_HANDLER(0x7515, OnRewardSelectReq);                       // 0x51B370
        PC_MSG_HANDLER(0x7516, OnFreeBattleTeamReq);                     // 0x51B7B0
        PC_MSG_HANDLER(0x7518, OnCallUserNPCReq);                        // 0x51BA80
        PC_MSG_HANDLER(0x7519, OnPartyCallReq);                          // 0x51BB70
        PC_MSG_HANDLER(0x751A, OnPartyCallMemberReq);                    // 0x51BD60
        PC_MSG_HANDLER(0x751C, RelayRequestB51A);                        // 0x51BF10
        PC_MSG_HANDLER(0x751D, OnReturnToSavedPlaceReq);                 // 0x51C050
    }
};

#undef PC_MSG_HANDLER

PC_MSG_TABLE_INIT g_PCMsgTableInit;

}  // namespace

// The message is dropped (asserted unless this is a player in a region).
int CGObjPC::vf422(DWORD dwArg1)
{
    CMsg* pMsg = (CMsg*)dwArg1;
    if (IsPC() != 1)
        BSAssertFail();
    if (!m_pRegionLink)
        BSAssertFail();
    pMsg->SkipRemaining();
    return (int)pMsg;
}

// sub_50EF70 (player in esi): the countdown (+0x202C) is 5 s, 20 s when the player is not safe
// (bSave 0 only: an active state 1 / 2 or a job state other than 4) and 60 s with a trade item.
void CGObjPC::Logout(BOOL bSave)
{
    vf426();
    SetStateByte11(4);
    m_adw2018[5] = 5;
    if (!bSave)
    {
        BYTE* pState = m_pLifeState;
        if (pState[13])
        {
            BYTE byState = pState[12];
            if (byState == 1 || byState == 2 || GetJobState() != 4)
                m_adw2018[5] = 20;
        }
    }
    if (IHaveTradeItem() == 1)
        m_adw2018[5] = 60;
    CloseTradeAndStall();
}

// sub_50EFF0 (player in ecx): the 0x7005 request: refused (0x801) in an active state 1 / 2, with
// a job state other than 4, in a free battle team, in a siege world during a siege or with a
// guild byte +0x44; refused (0x802) while teleporting. The answer echoes the request byte.
void CGObjPC::OnLogoutReq(CMsg* pMsg)
{
    BYTE* pState = m_pLifeState;
    if (pState[13])
    {
        BYTE byState = pState[12];
        BOOL bRefused = byState == 1 || byState == 2 || GetJobState() != 4 ||
                        m_byFreeBattleTeam;
        if (!bRefused)
        {
            GOBJ_POSITION pos;
            DWORD dwWorld = *(DWORD*)GetWorldID(&pos);
            if (GetSingleton_CGameWorldMgr()->IsSiegeWorld((WORD)dwWorld) == 1 &&
                GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
            {
                bRefused = TRUE;
            }
            else if (GetGuildByte44())
            {
                bRefused = TRUE;
            }
        }
        if (bRefused)
        {
            SendError(MSG_LOGOUT_ACK, LOGOUT_ERR_STATE);
            pMsg->SkipRemaining();
            return;
        }
    }
    if (GetTeleportState())
    {
        SendError(MSG_LOGOUT_ACK, LOGOUT_ERR_TELEPORT);
        pMsg->SkipRemaining();
        return;
    }
    Logout(TRUE);
    BYTE byMode = pMsg->ReadForwardOnly<BYTE>();
    CMsg* pAns = AllocMsgForPeer(MSG_LOGOUT_ACK);
    BYTE byCountdown = (BYTE)m_adw2018[5];
    BYTE byResult = 1;
    pAns->WriteBytes(&byResult, 1);
    pAns->WriteBytes(&byCountdown, 1);
    pAns->WriteBytes(&byMode, 1);
    SendMsgToPeer(pAns);
}

PFN_PC_STORAGE_OP g_apfnPCStorageOp[0x36];

C_ASSERT(sizeof(PFN_PC_STORAGE_OP) == 8);

// The equipment moves of the update and its sub-updates are collected (the update first for an
// operation 0 into / out of an equipment slot or an operation 7 out of one, the sub-updates
// first for 0x23 / 0x24; other operations do nothing). The items taken off leave the parameter
// keeper and lose their plus / set abilities; the items put on are attached. Any change applies
// the passive skills again and sends the character stats (slot 334). IDA named it after its log
// string; it is not a CGItemEquip method.
void CGObjPC::ApplyEquipChanges(STORAGE_UPDATE* pUpdate, WORD* pwResult)
{
    std::vector<CGItem*> vecEquipped;
    std::vector<CGItem*> vecUnequipped;
    BYTE byOperation = pUpdate->m_byOperation;
    if ((byOperation == 0 && (pUpdate->m_bySrcSlot < STORAGE_FIRST_INV_SLOT
                              || pUpdate->m_bySlot < STORAGE_FIRST_INV_SLOT))
        || (byOperation == 7 && pUpdate->m_bySrcSlot < STORAGE_FIRST_INV_SLOT))
    {
        OnEquipMoved(pUpdate, &vecEquipped, &vecUnequipped);
        for (size_t i = 0; i < pUpdate->m_vecSub.size(); ++i)
            OnEquipMoved(&pUpdate->m_vecSub.at(i), &vecEquipped, &vecUnequipped);
    }
    else
    {
        if (byOperation != 0x23 && byOperation != 0x24)
            return;
        for (size_t i = 0; i < pUpdate->m_vecSub.size(); ++i)
            OnEquipMoved(&pUpdate->m_vecSub.at(i), &vecEquipped, &vecUnequipped);
        OnEquipMoved(pUpdate, &vecEquipped, &vecUnequipped);
    }

    for (size_t i = 0; i < vecUnequipped.size(); ++i)
    {
        CGItem* pItem = vecUnequipped[i];
        RemoveItemParamEntries(pItem, 0);
        if (pItem->IsDevilSpirit() == 1)
        {
            // The DWORD 2 is compared as a WORD.
            DWORD dwResult = 2;
            ((CGItemEquip*)pItem)->DetachOptLevelBonus((WORD*)&dwResult);
            if (*(WORD*)&dwResult != 1)
                LogPrintf(0x2000000,
                          "CGItemEquip::DetachAbilityByItemOptLevel() - What the hell? -_-;");
        }
        // A set item taken off while nothing is put on loses its set ability first.
        if (pItem->IsSetItem() == 1 && vecEquipped.empty())
        {
            *pwResult = ((CGItemEquip*)pItem)->ApplyItemAbility(this, 2, 0);
            if (*pwResult != 1)
                return;
        }
        *pwResult = ((CGItemEquip*)pItem)->ApplyItemAbility(this, 3, 2);
        if (*pwResult != 1)
            return;
    }

    for (size_t i = 0; i < vecEquipped.size(); ++i)
        (vecEquipped[i])->ApplyEquipToOwner(this);
    if (!vecEquipped.empty() || !vecUnequipped.empty())
    {
        m_SkillBlock.ReapplyItemBuffs();
        SendCharStats();
    }
}

// The storage updater job of the update: AQ_SlotUpdater for parameter 0 == 1, the package item
// updater for the operations 8, 0x13, 0x18 and 0x2B, AQ_StorageUpdater otherwise. 1 when it is
// posted, 0x1811 otherwise (an update without a player asserts).
WORD STORAGE_UPDATE::Post()
{
    if (!m_pPC)
    {
        BSAssertFail();
        return STORAGE_ERR_POST_FAILED;
    }
    if (m_adwParam[0] == 1)
        return PostUpdaterJob(AQ_SlotUpdater::Alloc(), this);
    BYTE byOperation = m_byOperation;
    if (byOperation == 8 || byOperation == 0x13 || byOperation == 0x2B || byOperation == 0x18)
        return PostUpdaterJob(AQ_StorageUpdaterForPacakageItem::Alloc(), this);
    return PostUpdaterJob(AQ_StorageUpdater::Alloc(), this);
}

// dwArg1: the storage request (CMsg*). The player stops, the update is read and checked, the
// handler of the operation runs and the result is answered with 0xB034. A post failure (0x1811)
// disconnects the player, a broken equipment / avatar set too (without an answer).
void CGObjPC::StorageOperation(DWORD dwArg1)
{
    CMsg* pMsg = (CMsg*)dwArg1;
    StopMove(GetMoveAngle(), 1);
    STORAGE_UPDATE update;
    update.Read(pMsg);

    WORD wResult = 0;
    BYTE byOperation = update.m_byOperation;
    if ((GetMotionState() == 15 || m_SkillBlock.m_pStoneBuff) && byOperation == 0
        && (update.m_bySrcSlot < STORAGE_FIRST_INV_SLOT
            || update.m_bySlot < STORAGE_FIRST_INV_SLOT))
    {
        wResult = STORAGE_ERR_BUSY;
    }
    else if (GetLifeState() == 2 && byOperation != 0x18 && byOperation != 0x17)
    {
        wResult = STORAGE_ERR_DEAD;
    }
    else if (byOperation == 0x0E || byOperation == 0x0F || byOperation == 0x15
             || byOperation == 0x16 || byOperation == 0x22)
    {
        wResult = STORAGE_ERR_POST_FAILED;
    }
    else if (byOperation == 0x17)
    {
        // Only an operation 0x17 the server made itself (no session) passes, and it skips the
        // range check.
        if (pMsg->m_dwSessionID)
            wResult = STORAGE_ERR_POST_FAILED;
    }
    else
    {
        if (byOperation == 0 && IsCasting())
        {
            if (update.m_bySlot == 7)
            {
                CGItem* pItem = GetInventoryItem(update.m_bySrcSlot);
                if (pItem && pItem->IsShield())
                    wResult = STORAGE_ERR_BUSY;
            }
            else if (update.m_bySlot == 6)
            {
                wResult = STORAGE_ERR_BUSY;
            }
        }
        // An operation without handler is refused like one out of range.
        if (!wResult && (update.m_byOperation >= STORAGE_OP_COUNT
                         || !g_apfnPCStorageOp[update.m_byOperation]))
            wResult = STORAGE_ERR_INVALID_OP;
    }

    if (!wResult)
    {
        byOperation = update.m_byOperation;
        BYTE byState = m_pLifeState[6];
        if (byState == 4)
            wResult = STORAGE_ERR_BUSY;
        else if ((byState == 2 || byState == 7) && byOperation != 4 && byOperation != 5
                 && byOperation != 13)
            wResult = STORAGE_ERR_BUSY;
    }

    if (!wResult && update.m_byOperation == 0 && update.m_bySlot == 8)
    {
        CGItem* pItem = GetInventoryItem(update.m_bySrcSlot);
        if (pItem)
        {
            GOBJ_POSITION pos;
            GOBJ_POSITION* pPos = GetWorldID(&pos);
            CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(pPos->wGameWorldID);
            if (pWorld && !pWorld->CheckEquipItem(pItem))
                wResult = STORAGE_ERR_DENIED;
        }
    }

    if (!wResult)
    {
        if (m_pLifeState[0x13])
        {
            SetStateByte13(0);
            wResult = STORAGE_ERR_DENIED;
        }
        else
        {
            update.m_pPC = this;
            update.m_pPC2 = this;
            wResult = (this->*g_apfnPCStorageOp[update.m_byOperation])(&update);
            if (!m_Inventory.CheckEquipsetIntegrity()
                || !m_AvatarInventory.CheckAvatarsetIntegrity())
            {
                Disconnect(4);
                return;
            }
            if (wResult == STORAGE_RESULT_SILENT)
                return;
            if (wResult == 1)
            {
                switch (update.m_byOperation)
                {
                case 4:
                case 5:
                case 10:
                case 13:
                    {
                        CMsg* pAck = AllocMsgForPeer(MSG_STORAGE_ACK);
                        BYTE byOk = 1;
                        pAck->WriteBytes(&byOk, 1);
                        update.Write(pAck, 1);
                        SendMsgToPeer(pAck);
                    }
                    return;
                case 26:
                case 27:
                    return;
                default:
                    break;
                }

                ApplyEquipChanges(&update, &wResult);
                if (wResult != 1)
                    goto Error;
                wResult = update.Post();
                if (wResult == 1)
                    return;
                // The gold moved between the chest and the inventory goes back.
                byOperation = update.m_byOperation;
                if (byOperation == 0x0B || byOperation == 0x0C)
                {
                    if (update.m_pPC != this)
                        BSAssertFail();
                    __int64 nAmount = update.m_List.anValue[0];
                    m_nChestGold += update.m_byOperation == 0x0C ? -nAmount : nAmount;
                    OffsetGold(update.m_byOperation == 0x0C ? nAmount : -nAmount, 0, 1, 0);
                }
                else if (byOperation == 0x21 || byOperation == 0x20)
                {
                    if (update.m_pPC != this)
                        BSAssertFail();
                    __int64 nAmount = update.m_List.anValue[0];
                    // BUG(GS-877): the guild chest gold goes back into the chest gold (+0x1CA8),
                    // not into the guild chest gold (+0x2000).
                    m_nChestGold += update.m_byOperation == 0x20 ? -nAmount : nAmount;
                    OffsetGold(update.m_byOperation == 0x20 ? nAmount : -nAmount, 0, 1, 0);
                }
            }
        }
    }

Error:
    pMsg->SkipRemaining();
    SendError(MSG_STORAGE_ACK, wResult);
    if (wResult == STORAGE_ERR_POST_FAILED)
    {
        LogPrintf(0x1000000,
                  "PC::StorageOperation posting AsyncQuery failed. will be disconnected!!! "
                  "[op: %d][MsgProcState: %d]",
                  update.m_byOperation, m_pLifeState[4]);
        Disconnect(4);
    }
}

// The ID of a player is read; the first target of that player is selected for this one. A
// player in a state other than 0 (state 1 with a trade excepted) and the caster of the abnormal
// state 9 are refused. A target that is neither a character nor a structure gets {1, ID, 2, 1}.
void CGObjPC::OnSelectTargetOfReq(CMsg* pMsg)
{
    BYTE byState = m_pLifeState[6];
    if (byState && (byState != 1 || !m_dwTradeID))
    {
        SendSelectError(this, pMsg);
        return;
    }
    DWORD dwID;
    *pMsg >> dwID;
    if (m_AbnormalStatus.m_dwMask & (1 << SELECT_BLOCKING_STATUS))
    {
        Skill::sAbnormalStatus status(m_AbnormalStatus.m_aStatus[SELECT_BLOCKING_STATUS]);
        CGObjChar* pCaster = CGame::FindObjectByID(status.dwCasterID);
        if (pCaster == CGame::FindObjectByID(dwID))
        {
            SendSelectError(this, pMsg);
            return;
        }
    }
    CGObjChar* pOther = CGame::FindObjectByID(dwID);
    if (!pOther || !pOther->IsPC() || !GetFirstTarget((CGObjPC*)pOther))
    {
        SendSelectError(this, pMsg);
        return;
    }
    DWORD dwTargetID = GetFirstTarget((CGObjPC*)pOther)->m_dwGameID;
    CMsg* pAck = AllocMsgForPeer(MSG_SELECT_ACK);
    CGObjChar* pTarget = NULL;
    WORD wResult = FindTarget(dwTargetID, &pTarget, 0);
    BYTE byResult;
    if (wResult == 1)
    {
        byResult = 1;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&dwTargetID, 4);
        if (pTarget->IsChar() == 1 || pTarget->IsStruct())
        {
            m_RelationMgr.DetachFirst(0);
            if (pTarget != this)
            {
                pTarget->WriteAvailableInteractions((DWORD)this, pAck);
                if (pTarget->IsChar() && !pTarget->IsPet())
                {
                    // The index 0 is what the IsPet test leaves in eax.
                    m_RelationMgr.GetRelation(0)->Observe(pTarget, 2, 0x140);
                }
            }
            SendMsgToPeer(pAck);
            return;
        }
    }
    byResult = 2;
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&wResult, 2);
    SendMsgToPeer(pAck);
}

// The ID of an object is read; the world controller of the player selects it (an unknown ID
// answers 0xB045 error 3, a missing controller asserts).
void CGObjPC::OnWorldSelectReq(CMsg* pMsg)
{
    DWORD dwID;
    *pMsg >> dwID;
    CGObjChar* pObj = CGame::FindObjectByID(dwID);
    if (!pObj)
    {
        SendSelectError(this, pMsg);
        return;
    }
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        BSAssertFail();
        return;
    }
    static_cast<CWorldContextController*>(pController)->SelectObject(this, pObj);
}

// The resurrection option of a dead player (1: to town, 2: at the place of death up to level 10).
// An empty request disconnects; a handler of event 29 may take the request. During a siege a
// player in a siege world with the DWORD +0x1CD4 above 165 is ignored; the byte +0x1CB4 == 2
// resurrects at once.
void CGObjPC::OnResurrectReq(CMsg* pMsg)
{
    if (pMsg->GetUnreadSize() == 0)
    {
        Disconnect(4);
        return;
    }
    BYTE byOption = 0;
    *pMsg >> byOption;
    if (!m_EventHandlers.IsEventBlocked(EVENT_KIND_PC, EVENT_RESURRECT))
    {
        CGameEventArg arg;
        arg.WriteDWORD((DWORD)this);
        if (m_EventHandlers.Fire(EVENT_KIND_PC, EVENT_RESURRECT, &arg) == 3)
        {
            pMsg->SkipRemaining();
            return;
        }
    }
    if (GetLifeState() != 2)
        return;
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
        GOBJ_POSITION pos;
        WORD wWorldID = GetWorldID(&pos)->wGameWorldID;
        if (pMgr->IsSiegeWorld(wWorldID) && (int)m_dw1CD4 > 165)
            return;
    }
    if (*(BYTE*)&m_dw1CB4 == 2)
    {
        ResurrectWithRecovery(this);
        return;
    }
    if (byOption == 2)
    {
        if (GetMaxLevel() <= RESURRECT_MAX_LEVEL)
            ResurrectWithRecovery(this);
    }
    else if (byOption == 1)
    {
        ReturnToTown(0);
        GetSingleton_CLogBuilder()->LogChar(NULL, this, 21, 2, 0);
    }
}

// The ID of an NPC and the interaction kind are read. Kind 1 opens the item mall shop of the
// NPC (and checks the trijob for the two job changers), kind 35 starts the open market search (sub_51B580). The
// answer is {1, kind} (kind 10 is sent as 2; kind 12 adds a byte of the main process); then
// the talk state: 5 for kinds 2 and 10, 6 for the others (12 only with quotations; 35 none).
void CGObjPC::OnNPCTalkReq(CMsg* pMsg)
{
    Skill::sSkillActor* pBuff = m_SkillBlock.m_pHideBuff;
    if (pBuff)
        pBuff->End(0);
    if (IsMoving() == 1)
        StopMove(GetMoveAngle(), 1);
    if (m_pLifeState[6] || IsCasting())
    {
        pMsg->SkipRemaining();
        SendError(MSG_NPC_TALK_ACK, NPC_TALK_ERR_BUSY);
        return;
    }

    CGObjChar* pNPC = NULL;
    DWORD dwTargetID;
    *pMsg >> dwTargetID;
    BYTE byKind;
    *pMsg >> byKind;
    WORD wResult = FindTarget(dwTargetID, &pNPC, TARGET_FILTER_NPC);
    if (wResult == 1)
    {
        if (!pNPC->IsNPCNPC())
            wResult = NPC_TALK_ERR_TARGET;
        else if (!pNPC->HasInteraction(byKind))
            wResult = NPC_TALK_ERR_NO_INTERACT;
        else if (byKind == 1)
        {
            CShopAppGroup* pShop =
                GetSingleton_CGShopFactory()->FindGroupByNPC(pNPC->GetRefObjID());
            if (pShop)
                static_cast<CGShopAppGroup*>(pShop)->SendStockInfo(this);
            else
                wResult = NPC_TALK_ERR_TARGET;
            // The merchant changer refuses no job (0) and job 2, the thief agent changer every
            // job but 2.
            BOOL bChanger = FALSE;
            BOOL bRefused = FALSE;
            if (Util_StrCompareLocale(pNPC->GetCodeName(), "NPC_SD_MERCHANT_CHANGER") == 0)
            {
                bChanger = TRUE;
                if (GetTrijobBlock())
                {
                    BYTE byType = GetTrijobBlock()->GetJobType();
                    bRefused = byType == 0 || byType == 2;
                }
            }
            else if (Util_StrCompareLocale(pNPC->GetCodeName(), "NPC_SD_THIEF_AGENT_CHANGER")
                     == 0)
            {
                bChanger = TRUE;
                if (GetTrijobBlock())
                {
                    BYTE byType = GetTrijobBlock()->GetJobType();
                    bRefused = byType <= 1 || byType == 3;
                }
            }
            if (bChanger && !GetTrijobBlock())
            {
                BSAssertFail();
                wResult = NPC_TALK_ERR_TARGET;
            }
            else if (bRefused)
            {
                wResult = NPC_TALK_ERR_TRIJOB;
            }
        }
        else if (byKind == 35)
        {
            wResult = StartOpenMarketSearch();
        }
    }
    if (wResult != 1)
    {
        pMsg->SkipRemaining();
        SendError(MSG_NPC_TALK_ACK, wResult);
        return;
    }

    BYTE byAnswerKind = byKind;
    if (byKind == 10)
        byAnswerKind = 2;
    CMsg* pAck = AllocMsgForPeer(MSG_NPC_TALK_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    pAck->WriteBytes(&byAnswerKind, 1);
    if (byKind == 12)
        pAck->WriteBytes((BYTE*)GetSingleton_CMainProcess() + 0x42405, 1);
    SendMsgToPeer(pAck);
    if (byKind == 12)
        RenewTradeTimedJob(this);

    switch (byKind)
    {
    case 2:
        m_pLifeState[6] = PC_STATE_TALK;
        if (pNPC->IsFirstTalkMenuEnable())
            ShowFirstTalkMenu();
        else
            pNPC->RaiseEvent2(1, 0, this);
        break;
    case 10:
        m_pLifeState[6] = PC_STATE_TALK;
        pNPC->RaiseEvent2(18, 0, this);
        break;
    case 12:
        if (!static_cast<CGObjNPCNPC*>(pNPC)->m_mapQuotation.empty())
        {
            static_cast<CGObjNPCNPC*>(pNPC)->SendQuotation(this, NULL);
            m_pLifeState[6] = PC_STATE_MENU;
        }
        break;
    case 35:
        break;
    default:
        m_pLifeState[6] = PC_STATE_MENU;
        break;
    }
}

// The close request: the NPC of a talk (state 5) gets event 1 (slot 81, or slot 83 with the
// DWORD +0x2028 when it is set); the menu ends in every case.
void CGObjPC::OnCloseNPCReq(CMsg* pMsg)
{
    pMsg->SkipRemaining();
    CGObj* pNPC = GetFirstTarget(this);
    if (pNPC && m_pLifeState[6] == PC_STATE_TALK)
    {
        DWORD dwEvent = m_adw2018[4];
        if (dwEvent)
            pNPC->RaiseEventSingle(dwEvent, 1, (DWORD)this);
        else
            pNPC->RaiseEvent2(1, 1, this);
    }
    TerminateMenuReq();
}

// Every player observing the character that is alive (life state other than 3) gets the menu
// end 0xB04B {1}; then every observer leaves the publisher (argument 2).
void CGObjChar::EndObserverMenus()
{
    CPublisher& publisher = m_RelationMgr.m_Publisher;
    for (CPublisher::ObserverSet::iterator it = publisher.m_setObservers.begin();
         it != publisher.m_setObservers.end(); ++it)
    {
        CGObjChar* pObserver = (*it)->m_pOwner;
        if (pObserver && pObserver->IsPC() && pObserver->GetLifeState() != 3)
            SendMenuEnd(pObserver);
    }
    publisher.DetachAll(2);
}

// The menu of a player ends: a talk or menu (states 5 / 6) ends with the NPC (a trader cart
// registers the trader and renews the timed job of kind 7; another NPC gets event 10), the state
// goes to 0 and the first relation leaves; a pending talk flag (+0x1CA0) in state 0 only clears.
// Both answer {1}; any other state answers error 0x1C0D. The talk menu is cleared at the end.
void CGObjPC::TerminateMenuReq()
{
    BYTE byState = m_pLifeState[6];
    if (byState == PC_STATE_MENU || byState == PC_STATE_TALK)
    {
        CGObj* pNPC = GetFirstTarget(this);
        if (pNPC)
        {
            static_cast<PC_TRIJOB_BLOCK*>(GetTrijobBlock())->OnTalkEnd(pNPC);
            if (pNPC->IsNPCNPC() && !((CGObjNPCNPC*)pNPC)->m_mapQuotation.empty()
                && IHaveTradeItem())
            {
                GetSingleton_CGame();
                CGame::AddCaravan(m_dwGameID);
                char szDesc[0x100];
                sprintf_s(szDesc, 0x100, "Trader Registered, TradeRisk: %d",
                          GetTradeScaleLevel());
                GetSingleton_CLogBuilder()->LogChar(szDesc, this, 98, 0, 0);
                RenewTradeTimedJob(this);
            }
            else if (pNPC->IsNPCNPC())
            {
                pNPC->RaiseEvent2(10, 0, this);
            }
        }
        BYTE* pState = m_pLifeState;
        if (pState[6] == PC_STATE_TALK)
            m_bTalking = 0;
        pState[6] = 0;
        m_RelationMgr.DetachFirst(0);
        SendMenuEnd(this);
    }
    else if (byState == 0 && m_bTalking)
    {
        m_bTalking = 0;
        SendMenuEnd(this);
    }
    else
    {
        SendError(MSG_NPC_MENU_END, NPC_MENU_ERR_NOT_TALKING);
    }
    ClearTalkMenu();
}

// The slot byte and the TypeID WORD of the item are read; the item is used through its slot 306
// (DoJob) while it is locked. The answer is {1, slot, count left, TypeID}; 0x305C {player ID,
// RefObjID} goes to the region and the cool time of the item starts. A handler that takes one of
// the use events answers the error with the result so far (1 for the first event).
void CGObjPC::OnUseItemReq(CMsg* pMsg)
{
    if (m_SkillBlock.m_pStoneBuff)
    {
        SendError(MSG_USE_ITEM_ACK, (WORD)USE_ITEM_ERR_CANT_USE);
        return;
    }
    // The request of an older client is logged; the player is disconnected and the item is
    // still used.
    if (!(*pMsg->m_pSize & 0x8000))
    {
        Disconnect(4);
        LogPrintf(0x2000000, "Not Encoded Item Request (%s)", GetCharName());
    }
    if (QB_IsBlocked(QB_USE_ITEM))
    {
        pMsg->SkipRemaining();
        SendError(MSG_USE_ITEM_ACK, (WORD)USE_ITEM_ERR_BLOCKED);
        return;
    }
    BYTE* pLifeState = m_pLifeState;
    if (pLifeState[6] != 0 && pLifeState[6] != 1)
    {
        pMsg->SkipRemaining();
        SendError(MSG_USE_ITEM_ACK, (WORD)USE_ITEM_ERR_STATE);
        return;
    }
    if (pLifeState[4] == 1)
    {
        pMsg->SkipRemaining();
        SendError(MSG_USE_ITEM_ACK, 2);
        return;
    }

    int nCount = 0;
    WORD wTypeID = 0;
    DWORD dwSourceID = m_dwGameID;
    BYTE bySlot;
    *pMsg >> bySlot;
    *pMsg >> wTypeID;
    DWORD dwResult = 1;
    if ((BYTE)(bySlot - USE_ITEM_FIRST_SLOT) > USE_ITEM_SLOT_RANGE)
    {
        SendUseItemError(this, pMsg, USE_ITEM_ERR_SLOT);
        return;
    }
    CGItem* pItem = m_Inventory.GetItem(bySlot);
    if (!pItem)
    {
        SendUseItemError(this, pMsg, USE_ITEM_ERR_NO_ITEM);
        return;
    }
    if (pItem->GetRentState() != 1)
    {
        SendUseItemError(this, pMsg, USE_ITEM_ERR_RENT);
        return;
    }
    if (!m_EventHandlers.IsEventBlocked(0, EVENT_USE_ITEM) &&
        FireUseItemEvent(this, 0, pItem))
    {
        SendUseItemError(this, pMsg, dwResult);
        return;
    }

    WORD wTID;
    BOOL bJobItem = TypeID_Is3_3_13(GObj_Cast(pItem)->GetTID(&wTID)) &&
                    (*GObj_Cast(pItem)->GetTID(&wTID) & 0xF800) == 0x3000;
    if (GetLifeState() != 1 && (GetLifeState() != 2 || !bJobItem))
    {
        pMsg->SkipRemaining();
        SendUseItemError(this, pMsg, USE_ITEM_ERR_LIFE);
        return;
    }
    if (!pItem->CanUse())
    {
        SendUseItemError(this, pMsg, USE_ITEM_ERR_CANT_USE);
        return;
    }
    if (*GObj_Cast(pItem)->GetTID(&wTID) != wTypeID)
    {
        SendUseItemError(this, pMsg, 3);
        return;
    }
    if (!pItem->HasID64())
    {
        SendUseItemError(this, pMsg, 3);
        return;
    }
    if (pItem->IsExpendables() == 1 && pItem->GetStockCount() <= 0)
    {
        BSAssertFail();
        pItem->SetStockCount(1);
        SendUseItemError(this, pMsg, USE_ITEM_ERR_COUNT);
        return;
    }
    const RefObjItem* pRef = static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj);
    if ((DWORD)pRef->CoolTime > 0 &&
        !m_Block1F40.IsCoolTimeOver(pRef->CoolTimeID, pItem->GetRefObjID()))
    {
        SendUseItemError(this, pMsg, USE_ITEM_ERR_COOL_TIME);
        return;
    }
    if ((WORD)dwResult == 1 && (pItem->IsQuest_n_EventItem() || pItem->IsTypeID_3_3_15()))
    {
        StopMove(GetMoveAngle(), 1);
        GOBJ_POSITION pos;
        DWORD dwWorld = *(const DWORD*)GetWorldID(&pos);
        if (GetSingleton_CGameWorldMgr()->IsSiegeWorld((WORD)dwWorld))
        {
            SendUseItemError(this, pMsg, USE_ITEM_ERR_SIEGE);
            return;
        }
        if (pRef->SpecialFlag1 & SPECIAL_FLAG_FLAG_EVENT)
        {
            if (!pItem->m_pOwner)
            {
                BSAssertFail();
                SendUseItemError(this, pMsg, dwResult);
                return;
            }
            if (!GetSingleton_CFlagWorldManager()->AddEventParticipant(this))
            {
                SendUseItemError(this, pMsg, 2);
                return;
            }
        }
        else if (!GetSingleton_CQuestManager()->RaiseUseItemEvent(this, pItem))
        {
            SendUseItemError(this, pMsg, 2);
            return;
        }
    }
    if (!pItem->CheckReqLevel(this, (WORD*)&dwResult))
    {
        SendUseItemError(this, pMsg, dwResult);
        return;
    }
    if (pRef->GP > 0)
    {
        CGuildCommon* pGuild = (CGuildCommon*)m_pGuildMember;
        if (!pGuild || !pGuild->IsMemberMaster((DWORD)GetID64()))
        {
            SendUseItemError(this, pMsg, USE_ITEM_ERR_GUILD);
            return;
        }
    }
    if ((pRef->SpecialFlag1 & SPECIAL_FLAG_OWNED) && !pItem->m_pOwner)
    {
        BSAssertFail();
        SendUseItemError(this, pMsg, dwResult);
        return;
    }

    DWORD dwRefObjID = pItem->GetRefObjID();
    __int64 nSerial = pItem->GetSerial();
    DWORD dwTID = *GObj_Cast(pItem)->GetTID(&wTID);
    wTypeID = (WORD)dwTID;
    pItem->SetItemLock(1);
    dwResult = pItem->DoJob(&nCount, pMsg, (DWORD)&dwSourceID);
    pItem->SetItemLock(0);
    if (!m_EventHandlers.IsEventBlocked(2, EVENT_USE_ITEM) &&
        FireUseItemEvent(this, 2, pItem))
    {
        SendUseItemError(this, pMsg, dwResult);
        return;
    }
    if ((WORD)dwResult == 1 &&
        (TypeID_IsCashItem(&wTypeID) || TypeID_Is3_3_12_1to3(&wTypeID) ||
         TypeID_Is3_3_1_8(&wTypeID)) &&
        !TypeID_Is3_3_1_1(&wTypeID) && !TypeID_Is3_3_1_2(&wTypeID))
    {
        GetSingleton_CLogBuilder()->LogItem(this, NULL, LOG_OP_USE_ITEM, bySlot, 0xFF, nCount,
                                            dwRefObjID, NULL, NULL, 0);
    }
    if (nCount)
    {
        if ((WORD)dwResult != 1)
        {
            SendUseItemError(this, pMsg, dwResult);
            return;
        }
        pItem->SetStockCount(nCount);
    }
    // The last item of the stack is deleted whatever slot 306 answered.
    else if (!DelItem_EXT(0, bySlot, (DWORD)-1, (DWORD)&dwResult, 2, 0))
    {
        SendUseItemError(this, pMsg, USE_ITEM_ERR_DELETE);
        return;
    }
    if ((WORD)dwResult != 1)
    {
        SendUseItemError(this, pMsg, dwResult);
        return;
    }

    CMsg* pAck = AllocMsgForPeer(MSG_USE_ITEM_ACK);
    DWORD dwCount = (WORD)nCount;
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    pAck->WriteBytes(&bySlot, 1);
    pAck->WriteBytes(&dwCount, 2);
    pAck->WriteBytes(&dwTID, 2);
    SendMsgToPeer(pAck);
    CMsg* pRegion = GameMsg_Alloc(MSG_USE_ITEM_REGION);
    pRegion->WriteBytes(&dwSourceID, 4);
    pRegion->WriteBytes(&dwRefObjID, 4);
    SendToRegion(this, pRegion);
    if ((DWORD)pRef->CoolTime > 0)
        m_Block1F40.StartItemCoolTime(dwRefObjID, pRef->CoolTimeID, pRef->CoolTime, nSerial);
}

// The points come from RemainStatPoint (0 when there are none or too few; negative arguments
// assert); each stat is written to the record and to the parameter keeper, then the character
// stats are sent (slot 334). 1 on success.
int CGObjPC::InvestStatPoints(int nStr, int nInt)
{
    if (nStr < 0 || nInt < 0)
        BSAssertFail();
    short sPoints = PCRecord(this)->RemainStatPoint;
    if (!sPoints || sPoints < nStr + nInt)
        return 0;
    if (nStr)
    {
        sPoints = (short)(sPoints - nStr);
        if (sPoints < 0)
            BSAssertFail();
        PCRecord(this)->SetColumn(&InstancePCData::RemainStatPoint, sPoints);
        PCRecord(this)->SetColumn(&InstancePCData::Strength,
                                 (short)(nStr + PCRecord(this)->Strength));
        m_Param.Set(PARAM_STRENGTH, 0, 0, (float)(WORD)PCRecord(this)->Strength);
    }
    if (nInt)
    {
        sPoints = (short)(sPoints - nInt);
        if (sPoints < 0)
            BSAssertFail();
        PCRecord(this)->SetColumn(&InstancePCData::RemainStatPoint, sPoints);
        PCRecord(this)->SetColumn(&InstancePCData::Intellect,
                                 (short)(nInt + PCRecord(this)->Intellect));
        m_Param.Set(PARAM_INTELLECT, 0, 0, (float)(WORD)PCRecord(this)->Intellect);
    }
    SendCharStats();
    return 1;
}

void CGObjPC::OnStrPointReq(CMsg* /*pMsg*/)
{
    InvestOnePoint(this, MSG_STR_POINT_ACK, 1, 0, 24);
}

void CGObjPC::OnIntPointReq(CMsg* /*pMsg*/)
{
    InvestOnePoint(this, MSG_INT_POINT_ACK, 0, 1, 25);
}

void CGObjPC::OnGachaReq(CMsg* pMsg)
{
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    CGObjChar* pTarget = NULL;
    WORD wResult = FindTarget(dwTargetID, &pTarget, TARGET_FILTER_NPC);
    if (wResult != 1)
    {
        SendError(MSG_GACHA_ACK, wResult);
        return;
    }
    wResult = static_cast<CGObjNPCNPC*>(pTarget)->OnGachaRequest(this, pMsg);
    if (wResult != 1)
        SendError(MSG_GACHA_ACK, wResult);
}

void CGObjPC::OnInteraction18Req(CMsg* pMsg)
{
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    CGObjChar* pTarget = NULL;
    WORD wResult = FindTarget(dwTargetID, &pTarget, TARGET_FILTER_NPC);
    if (wResult != 1)
    {
        SendError(MSG_INTERACTION18_ACK, wResult);
        return;
    }
    wResult = static_cast<CGObjNPCNPC*>(pTarget)->OnInteraction18Request(this);
    if (wResult != 1)
        SendError(MSG_INTERACTION18_ACK, wResult);
}

// Byte 1 mounts the COS of the ID (refused with 5 in motion state, 11 in an active state), byte 0
// dismounts (refused with 5 unless the state byte 14 is 1); anything else answers 2.
void CGObjPC::OnMountReq(CMsg* pMsg)
{
    BYTE byMount = pMsg->ReadForwardOnly<BYTE>();
    DWORD dwGameID = pMsg->ReadForwardOnly<DWORD>();
    WORD wResult = 2;
    if (byMount == 1)
    {
        if (GetMotionState())
        {
            SendError(MSG_MOUNT_ACK, 5);
            return;
        }
        if (m_pLifeState[13])
        {
            SendError(MSG_MOUNT_ACK, 11);
            return;
        }
        if (MountCOS(&wResult, dwGameID))
            return;
    }
    else if (!byMount)
    {
        if (m_pLifeState[14] != 1)
        {
            SendError(MSG_MOUNT_ACK, 5);
            return;
        }
        if (DismountCOS(&wResult))
            return;
    }
    SendError(MSG_MOUNT_ACK, wResult);
}

WORD CGObjPC::OnCOSCommandReq(CMsg* pMsg)
{
    DWORD dwGameID = pMsg->ReadForwardOnly<DWORD>();
    return m_COSManager.OnCOSCommand(dwGameID, pMsg);
}

BOOL CGObjPC::AddPetData(CharData* pData)
{
    return m_COSManager.AddPetData(pData);
}

// The reason block goes to the unused fourth argument of ReleaseCOSByID; a failure disconnects
// the player (4).
void CGObjPC::ReleaseCOS(DWORD* pdwReason, BYTE byFlag, DWORD dwArg, DWORD dwCOSGameID)
{
    if (!m_COSManager.ReleaseCOSByID(dwCOSGameID, dwArg, byFlag, (DWORD)pdwReason))
    {
        LogPrintf(0x1000000, "PC::RelaseCOS() Failed!!!");
        Disconnect(4);
    }
}

// The two DWORDs of the request are read; the service of kind 5 with the values
// (COMPOSITE_WORK_USED_ITEM_LIMIT, the second DWORD) handles the message when it has a count left (0x18C6
// without one) and is used once; the answer is {1, both DWORDs}, an error 2 without a service.
void CGObjPC::OnServiceUseReq(CMsg* pMsg)
{
    WORD wResult = 2;
    DWORD dwArg1 = pMsg->ReadForwardOnly<DWORD>();
    DWORD dwArg2 = pMsg->ReadForwardOnly<DWORD>();
    CTimedJob* pEntry = m_TimedJobMgr.FindCompositeItemJob(COMPOSITE_WORK_USED_ITEM_LIMIT, dwArg2);
    if (pEntry)
    {
        void* pObj = *(void**)((BYTE*)pEntry + 0x14);
        if (pObj)
        {
            CUsedObjectLimit* pWork = (CUsedObjectLimit*)pObj;
            if ((BYTE)pWork->GetRemainCount())
            {
                wResult = pWork->Use(pMsg);
                if (wResult == 1)
                {
                    pWork->UseOnce();
                    CMsg* pAck = AllocMsgForPeer(MSG_SERVICE_USE_ACK);
                    BYTE byOk = 1;
                    pAck->WriteBytes(&byOk, 1);
                    pAck->WriteBytes(&dwArg1, 4);
                    pAck->WriteBytes(&dwArg2, 4);
                    SendMsgToPeer(pAck);
                    return;
                }
            }
            else
            {
                wResult = 0x18C6;
            }
        }
    }
    SendError(MSG_SERVICE_USE_ACK, wResult);
}

// The same for the composite work COMPOSITE_WORK_BUFF_ITEM through sub_654790; the answer is {result byte,
// both DWORDs}.
void CGObjPC::OnServiceUse2Req(CMsg* pMsg)
{
    WORD wResult = 2;
    DWORD dwArg1 = pMsg->ReadForwardOnly<DWORD>();
    DWORD dwArg2 = pMsg->ReadForwardOnly<DWORD>();
    CTimedJob* pEntry = m_TimedJobMgr.FindCompositeItemJob(COMPOSITE_WORK_BUFF_ITEM, dwArg2);
    if (!pEntry)
    {
        SendError(MSG_SERVICE_USE2_ACK, wResult);
        return;
    }
    void* pObj = *(void**)((BYTE*)pEntry + 0x14);
    if (!pObj)
    {
        SendError(MSG_SERVICE_USE2_ACK, wResult);
        return;
    }
    wResult = ((CUsedObjectLimit*)pObj)->UseAvatarNotice();
    if (wResult != 1)
    {
        SendError(MSG_SERVICE_USE2_ACK, wResult);
        return;
    }
    CMsg* pAck = AllocMsgForPeer(MSG_SERVICE_USE2_ACK);
    BYTE byResult = (BYTE)wResult;
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwArg1, 4);
    pAck->WriteBytes(&dwArg2, 4);
    SendMsgToPeer(pAck);
}

// The item mall shop of the WORD ID is sent (error 2 without a shop or when sending fails).
void CGObjPC::OnSilkmallShopReq(CMsg* pMsg)
{
    WORD wShopID = pMsg->ReadForwardOnly<WORD>();
    CShopAppGroup* pShop = GetSingleton_CGShopFactory()->FindGroup(wShopID);
    if (!pShop || !static_cast<CGShopAppGroup*>(pShop)->SendStockInfo(this))
        SendError(MSG_SILKMALL_SHOP_ACK, 2);
}

WORD CGObjPC::FindTradeNPC(DWORD dwTargetID)
{
    CGObjChar* pNPC = NULL;
    WORD wResult = FindInteractionNPC(&pNPC, dwTargetID);
    if (wResult != 1)
        return wResult;
    return pNPC->HasInteraction(1) ? 1 : 3;
}

// The buy back from an NPC: the buy back list of the player handles the rest of the message.
void CGObjPC::OnBuyBackReq(CMsg* pMsg)
{
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    WORD wResult = FindTradeNPC(dwTargetID);
    if (wResult != 1)
    {
        pMsg->SkipRemaining();
        SendError(MSG_BUY_BACK_ACK, wResult);
        return;
    }
    wResult = m_BuyBackList.BuyBack(this, pMsg);
    if (wResult != 1)
        SendError(MSG_BUY_BACK_ACK, wResult);
}

// The chest of an NPC: a player whose chest is not loaded (+0x1D88 0 or +0x1D8C -1) asks the
// NPC (interaction 3); a loaded chest answers 0x1C0E unless the flag byte is 1.
void CGObjPC::OnChestReq(CMsg* pMsg)
{
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    CGObjChar* pNPC = NULL;
    WORD wResult = FindTarget(dwTargetID, &pNPC, TARGET_FILTER_NPC);
    if (wResult == 1)
    {
        BYTE byFlag = pMsg->ReadForwardOnly<BYTE>();
        const DWORD* pdwChest = (const DWORD*)((BYTE*)&m_Chest + 0x14);
        if (pdwChest[0] && pdwChest[1] != 0xFFFFFFFF)
        {
            if (byFlag != 1)
                SendError(MSG_CHEST_ACK, 0x1C0E);
            return;
        }
        wResult = static_cast<CGObjNPCNPC*>(pNPC)->OnChestRequest(this);
        if (wResult == 1)
            return;
    }
    SendError(MSG_CHEST_ACK, wResult);
}

// A pet of the player goes back into its item: only a living player (life state 1) without the
// state bytes 13 / 19 (0x440D / 0x4420; else 0x4411), the pet within 100 units and its command
// source not busy (+0xBC; 0x440D); errors 3 (no pet), 4 (too far), 2 (no item object or the
// job failed).
void CGObjPC::OnCOSStoreReq(CMsg* pMsg)
{
    if (m_pLifeState[13])
    {
        pMsg->SkipRemaining();
        SendError(MSG_COS_STORE_ACK, 0x440D);
        return;
    }
    if (GetLifeState() != 1)
    {
        pMsg->SkipRemaining();
        SendError(MSG_COS_STORE_ACK, 0x4411);
        return;
    }
    if (m_pLifeState[19] == 2)
    {
        pMsg->SkipRemaining();
        SendError(MSG_COS_STORE_ACK, 0x4420);
        return;
    }
    DWORD dwGameID = pMsg->ReadForwardOnly<DWORD>();
    COSData* pData = m_COSManager.FindData(dwGameID);
    if (!pData)
    {
        SendError(MSG_COS_STORE_ACK, 3);
        return;
    }
    CGObjCOS* pCOS = pData->m_pCOS;
    if (!pCOS)                                  // as a missing entry
    {
        SendError(MSG_COS_STORE_ACK, 3);
        return;
    }
    GOBJ_PLACE& cosPlace = pCOS->GetPlace();
    GOBJ_PLACE& pcPlace = GetPlace();
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &cosPlace.pos, &pcPlace.pos, &cosPlace.wRegionID,
                       &pcPlace.wRegionID);
    if (vOffset.Length() >= 100.0)
    {
        SendError(MSG_COS_STORE_ACK, 4);
        return;
    }
    if (*(DWORD*)((BYTE*)pCOS->m_pCmdSource + 0xBC))
    {
        SendError(MSG_COS_STORE_ACK, 0x440D);
        return;
    }
    if (!CGame::FindObjectByID(pData->m_dwItemID) || !m_COSManager.StoreCOS(pData))
        SendError(MSG_COS_STORE_ACK, 2);
}

// The name of a COS without one: 1 .. 12 characters (else 5), a valid character name (else
// 0x440E), then the naming job (its error otherwise).
void CGObjPC::OnCOSRenameReq(CMsg* pMsg)
{
    DWORD dwGameID = pMsg->ReadForwardOnly<DWORD>();
    std::string strName;
    *pMsg >> strName;                               // sub_404B60 (CMsg::operator>>)
    if (strName.size() == 0 || strName.size() > COS_NAME_MAX)
    {
        SendError(MSG_COS_RENAME_ACK, 5);
        return;
    }
    if (!GetSingleton_CGame()->IsValidCharName(strName))
    {
        SendError(MSG_COS_RENAME_ACK, 0x440E);
        return;
    }
    WORD wError = 1;
    if (!m_COSManager.RequestRename(dwGameID, &strName, &wError))
        SendError(MSG_COS_RENAME_ACK, wError);
}

// The option of a gold / silk pet: {1, ID, kind, option} or the error of SetPetOption.
void CGObjPC::OnPetOptionReq(CMsg* pMsg)
{
    DWORD dwGameID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
    DWORD dwOption = pMsg->ReadForwardOnly<DWORD>();
    WORD wResult = CGObjPC_COSManager::SetPetOption(dwOption, &m_COSManager, dwGameID,
                                                    byKind);
    if (wResult != 1)
    {
        SendError(MSG_PET_OPTION_ACK, wResult);
        return;
    }
    CMsg* pAck = AllocMsgForPeer(MSG_PET_OPTION_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    pAck->WriteBytes(&dwGameID, 4);
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&dwOption, 4);
    SendMsgToPeer(pAck);
}

// The release of a COS that is not a pet (error 5): a cart drops its items first (slot 398);
// the entry is released (error 2 when that fails), answer {1}.
void CGObjPC::OnCOSReleaseReq(CMsg* pMsg)
{
    DWORD dwGameID = pMsg->ReadForwardOnly<DWORD>();
    COSData* pData = m_COSManager.FindData(dwGameID);
    if (!pData || !pData->m_pCOS || pData->m_pCOS->IsPet() == 1)
    {
        SendError(MSG_COS_RELEASE_ACK, 5);
        return;
    }
    if (pData->m_pCOS->IsCart() == 1)
        pData->m_pCOS->DropItems(NULL);
    // The error DWORD goes to the unused fourth argument; it stays 2.
    DWORD dwError = 2;
    if (!m_COSManager.ReleaseCOSByID(dwGameID, FALSE, 1, (DWORD)&dwError))
    {
        SendError(MSG_COS_RELEASE_ACK, (WORD)dwError);
        return;
    }
    CMsg* pAck = AllocMsgForPeer(MSG_COS_RELEASE_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    SendMsgToPeer(pAck);
}

// The cart is sold to an NPC in a menu (state 6) that offers interaction 11 (else 3): kind 3
// only (else 5), a sellable cart (0x440A) without items (0x440B), the state byte 14 not 1
// (0x4409). The player gets the price of the reference (1 .. 10,000,000; reason 8) and the
// cart is released; answer {1, kind}. Other states are ignored.
void CGObjPC::OnCOSSellReq(CMsg* pMsg)
{
    if (m_pLifeState[6] != 6)
        return;
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwTargetID) != 1
        || pNPC->m_setInteractionPerGObj.find(11) == pNPC->m_setInteractionPerGObj.end())
    {
        SendError(MSG_COS_SELL_ACK, 3);
        return;
    }
    CGObjCOS* pCart = m_COSManager.GetCart();
    if (!pCart)
    {
        SendError(MSG_COS_SELL_ACK, 5);
        return;
    }
    BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
    if (byKind != 3)
    {
        SendError(MSG_COS_SELL_ACK, 5);
        return;
    }
    if (!pCart->CanSell())
    {
        SendError(MSG_COS_SELL_ACK, 0x440A);
        return;
    }
    if (pCart->InventoryHasItem() == 1)
    {
        SendError(MSG_COS_SELL_ACK, 0x440B);
        return;
    }
    if (m_pLifeState[14] == 1)
    {
        SendError(MSG_COS_SELL_ACK, 0x4409);
        return;
    }
    const BYTE* pRef = *(const BYTE**)((BYTE*)pCart->m_pRecord + 0x18);
    int nPrice = *(const int*)(pRef + 0xB0);
    if (nPrice < 1)
        nPrice = 1;
    else if (nPrice >= COS_SELL_PRICE_MAX)
        nPrice = COS_SELL_PRICE_MAX;
    OffsetGold(nPrice, 8, 1, 0);
    DWORD dwReason = 1;
    ReleaseCOS(&dwReason, 0, 1, pCart->m_dwGameID);
    CMsg* pAck = AllocMsgForPeer(MSG_COS_SELL_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    pAck->WriteBytes(&byKind, 1);
    SendMsgToPeer(pAck);
}

// The NPC ID and the job type (1 .. 3) are read. A player from level 20 without a job, with the
// fee of 5000 x (level - 20) and without the rejoin delay joins: a trader through
// _InsertCharTrijobSafeTradeData (kind 6, posted with 1), the others through
// _QueryOldTrijobInfo (kind 0, posted with 0). Only byte 0 of the job data is set.
void CGObjPC::OnTrijobJoinReq(CMsg* pMsg)
{
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byType = pMsg->ReadForwardOnly<BYTE>();
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwTargetID) != 1)
    {
        SendError(MSG_TRIJOB_JOIN_ACK, 3);
        return;
    }
    BYTE byInteraction;
    switch (byType)
    {
    case 1:
    case 2:
    case 3:
        byInteraction = (BYTE)(INTERACTION_TRIJOB_FIRST + byType - 1);
        break;
    default:
        SendError(MSG_TRIJOB_JOIN_ACK, TRIJOB_ERR_TYPE);
        return;
    }
    if (!pNPC->HasInteraction(byInteraction))
    {
        SendError(MSG_TRIJOB_JOIN_ACK, TRIJOB_ERR_INTERACTION);
        return;
    }
    if (GetLevel() < TRIJOB_MIN_LEVEL)
    {
        SendError(MSG_TRIJOB_JOIN_ACK, TRIJOB_ERR_LEVEL);
        return;
    }
    if (m_Trijob.GetJobType())
    {
        SendError(MSG_TRIJOB_JOIN_ACK, TRIJOB_ERR_HAS_JOB);
        return;
    }
    CInstancePC* pRecord = (CInstancePC*)m_pRecord;
    if (pRecord->RemainGold < (__int64)(TRIJOB_JOIN_FEE * (GetLevel() - TRIJOB_MIN_LEVEL)))
    {
        SendError(MSG_TRIJOB_JOIN_ACK, TRIJOB_ERR_GOLD);
        return;
    }
    if (((CTimedJobManager*)&m_TimedJobMgr)->HasJobWithID(TIMED_JOB_PENALTY, 2) == 1)
    {
        SendError(MSG_TRIJOB_JOIN_ACK, TRIJOB_ERR_SERVICE);
        return;
    }
    TRIJOB_JOB_DATA data;
    data.byValue = byType;
    BOOL bPosted;
    if (byType == 1)
        bPosted = PostTrijobJob(this, TRIJOB_INSERT_SAFE_TRADE, data, 1);
    else
        bPosted = PostTrijobJob(this, TRIJOB_QUERY_OLD_INFO, data, 0);
    if (!bPosted)
        SendError(MSG_TRIJOB_JOIN_ACK, 2);
}

// The NPC ID is read; the player leaves his job at its NPC. A trader leaves through
// _DeleteCharTrijobSafeTradeData (kind 7); a hunter / thief at once with the rejoin delay, the
// save and {1}.
void CGObjPC::OnTrijobLeaveReq(CMsg* pMsg)
{
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwTargetID) != 1)
    {
        SendError(MSG_TRIJOB_LEAVE_ACK, 3);
        return;
    }
    BYTE byType = m_Trijob.GetJobType();
    if (byType < 1 || byType > 3)
    {
        SendError(MSG_TRIJOB_LEAVE_ACK, TRIJOB_ERR_TYPE);
        return;
    }
    if (!pNPC->HasInteraction((BYTE)(INTERACTION_TRIJOB_FIRST + byType - 1)))
    {
        SendError(MSG_TRIJOB_LEAVE_ACK, TRIJOB_ERR_INTERACTION);
        return;
    }
    if (GetJobState() != TRIJOB_JOB_STATE)
    {
        SendError(MSG_TRIJOB_LEAVE_ACK, TRIJOB_ERR_NO_JOB_STATE);
        return;
    }
    if (m_QuestManager.Sub572340() == 1)
    {
        SendError(MSG_TRIJOB_LEAVE_ACK, TRIJOB_ERR_QUEST);
        return;
    }
    if (m_Trijob.GetJobType() == 1)
    {
        TRIJOB_JOB_DATA data;
        data.byValue = m_Trijob.GetJobType();
        if (!PostTrijobJob(this, TRIJOB_DELETE_SAFE_TRADE, data, 0))
            SendError(MSG_TRIJOB_LEAVE_ACK, 2);
        return;
    }
    RegisterTimedJob(2, 2, TRIJOB_REJOIN_DELAY, 0, 0, 0, 0, 0, 0, 0);
    m_Trijob.ResetJob();
    // byte_AE07FC: the empty text.
    PassTextToRecord("");
    BackupData(0x480, 0);
    CMsg* pAck = AllocMsgForPeer(MSG_TRIJOB_LEAVE_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    SendMsgToPeer(pAck);
}

// The NPC ID, the kind and the nick name are read. Kind 0 asks whether the name may be taken
// (_CanAssignThisNickName, kind 1), kind 1 takes it (_AssignNickName, kind 2; 2 .. 12
// characters, 50000 x level gold when the player has a nick name). Both are posted with 1. An
// error answers {2, error, kind, name}.
void CGObjPC::OnTrijobNickNameReq(CMsg* pMsg)
{
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
    std::string strName;
    *pMsg >> strName;                               // sub_404B60 (CMsg::operator>>)
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwTargetID) != 1)
    {
        SendNickNameError(this, 3, byKind, strName);
        return;
    }
    BYTE byType = m_Trijob.GetJobType();
    if (byType < 1 || byType > 3)
    {
        SendNickNameError(this, TRIJOB_ERR_TYPE, byKind, strName);
        return;
    }
    if (!pNPC->HasInteraction((BYTE)(INTERACTION_TRIJOB_FIRST + byType - 1)))
    {
        SendNickNameError(this, TRIJOB_ERR_INTERACTION, byKind, strName);
        return;
    }
    if (GetJobState() != TRIJOB_JOB_STATE)
    {
        SendNickNameError(this, TRIJOB_ERR_NO_JOB_STATE, byKind, strName);
        return;
    }
    if (!g_pGame)
        BSAssertFail();
    if (!g_pGame->IsValidCharName(strName))
    {
        SendNickNameError(this, TRIJOB_ERR_NAME, byKind, strName);
        return;
    }
    int nJobKind = TRIJOB_ASSIGN_NICKNAME;
    if (!byKind)
    {
        nJobKind = TRIJOB_CAN_ASSIGN_NICKNAME;
    }
    else if (byKind == 1)
    {
        if (strName.size() > TRIJOB_NAME_MAX || strName.size() < TRIJOB_NAME_MIN)
        {
            SendNickNameError(this, TRIJOB_ERR_NAME, byKind, strName);
            return;
        }
        CInstancePC* pRecord = (CInstancePC*)m_pRecord;
        if (lstrlenA(GetNickName()) > 0 &&
            pRecord->RemainGold < (__int64)(TRIJOB_RENAME_FEE * GetLevel()))
        {
            SendNickNameError(this, TRIJOB_ERR_GOLD, byKind, strName);
            return;
        }
    }
    else
    {
        SendNickNameError(this, TRIJOB_ERR_INTERACTION, byKind, strName);
        return;
    }
    char szName[0x40];
    // Kind 0 does not limit the name length: a name that does not fit the buffer is refused.
    if (strName.size() >= sizeof(szName))
    {
        SendNickNameError(this, TRIJOB_ERR_NAME, byKind, strName);
        return;
    }
    strcpy_s(szName, sizeof(szName), strName.c_str());
    TRIJOB_JOB_DATA data;
    memcpy(&data, szName, sizeof(data));
    if (!PostTrijobJob(this, nJobKind, data, 1))
        SendNickNameError(this, 2, byKind, strName);
}

// The NPC ID, the job type (1 .. 3) and the kind (0, 1) are read; the ranking data of the
// reference data is answered {1, type, kind, the bytes}.
void CGObjPC::OnTrijobRankingReq(CMsg* pMsg)
{
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byType = pMsg->ReadForwardOnly<BYTE>();
    BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwTargetID) != 1)
    {
        SendRankingError(this, 3, byType, byKind);
        return;
    }
    if (!byType || byType > 3)
    {
        SendRankingError(this, TRIJOB_ERR_TYPE, byType, byKind);
        return;
    }
    TRIJOB_RANKING_DATA* pData;
    if (!byKind)
    {
        pData = RefData_TrijobRankings(GetSingleton_CGameReferenceData(), 0x990)->at(byType - 1);
    }
    else if (byKind == 1)
    {
        pData = RefData_TrijobRankings(GetSingleton_CGameReferenceData(), 0x9A0)->at(byType - 1);
    }
    else
    {
        SendRankingError(this, TRIJOB_ERR_INTERACTION, byType, byKind);
        return;
    }
    pData->nPos = 0;
    CMsg* pAck = AllocMsgForPeer(MSG_TRIJOB_RANKING_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    pAck->WriteBytes(&byType, 1);
    pAck->WriteBytes(&byKind, 1);
    int nPos = pData->nPos;
    int nSize = pData->nSize;
    if (nPos < 0 || nPos >= pData->nCapacity)
        BSAssertFail();
    pAck->WriteBytes(pData->pData + nPos, (WORD)nSize);
    SendMsgToPeer(pAck);
}

// The NPC ID and the operation are read. A hunter / thief sees the reward of his job (op 0,
// {1, 0, reward}) or takes it as gold (op 1, {1, 1, reward}, the save and the log 96).
void CGObjPC::OnTrijobRewardReq(CMsg* pMsg)
{
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byOp = pMsg->ReadForwardOnly<BYTE>();
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwTargetID) != 1)
    {
        SendRewardError(this, 3, byOp);
        return;
    }
    BYTE byInteraction;
    switch (m_Trijob.GetJobType())
    {
    case 2:
        byInteraction = 21;
        break;
    case 3:
        byInteraction = 22;
        break;
    default:
        SendRewardError(this, TRIJOB_ERR_TYPE, byOp);
        return;
    }
    if (!pNPC->HasInteraction(byInteraction))
    {
        SendRewardError(this, TRIJOB_ERR_INTERACTION, byOp);
        return;
    }
    if (!byOp)
    {
        DWORD dwReward = m_Trijob.GetReward();
        CMsg* pAck = AllocMsgForPeer(MSG_TRIJOB_REWARD_ACK);
        BYTE byOk = 1;
        pAck->WriteBytes(&byOk, 1);
        pAck->WriteBytes(&byOp, 1);
        pAck->WriteBytes(&dwReward, 4);
        SendMsgToPeer(pAck);
        return;
    }
    if (byOp != 1)
    {
        SendRewardError(this, TRIJOB_ERR_INTERACTION, byOp);
        return;
    }
    DWORD dwReward = m_Trijob.GetReward();
    if (!dwReward)
    {
        SendRewardError(this, TRIJOB_ERR_NO_REWARD, byOp);
        return;
    }
    OffsetGold((__int64)dwReward, 12, 1, 0);
    m_Trijob.ClearReward();
    CMsg* pAck = AllocMsgForPeer(MSG_TRIJOB_REWARD_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    pAck->WriteBytes(&byOp, 1);
    pAck->WriteBytes(&dwReward, 4);
    SendMsgToPeer(pAck);
    BackupData(0x480, 0);
    GetSingleton_CLogBuilder()->LogChar(NULL, this, 0x60, dwReward, 0);
}

// The NPC ID is read; the old jobs of the player are queried (_GetOldTrijobData, kind 5).
void CGObjPC::OnTrijobOldDataReq(CMsg* pMsg)
{
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwTargetID) != 1)
    {
        SendError(MSG_TRIJOB_OLD_DATA_ACK, 3);
        return;
    }
    TRIJOB_JOB_DATA data;
    memset(&data, 0, sizeof(data));
    if (!PostTrijobJob(this, TRIJOB_GET_OLD_DATA, data, 0))
        SendError(MSG_TRIJOB_OLD_DATA_ACK, 2);
}

// The NPC ID is read. 0x703E repairs through the NPC (CGObjNPCNPC 0x4C7A10), 0x703F answers 5;
// the save (0xC0), {1} on the answer opcode and the log of the gold spent.
void CGObjPC::OnRepairReq(CMsg* pMsg)
{
    CGObjChar* pNPC = NULL;
    DWORD dwTargetID;
    *pMsg >> dwTargetID;
    WORD wAck = 0;
    WORD wOpcode = pMsg->GetOpcode();
    if (wOpcode == MSG_REPAIR_REQ)
        wAck = MSG_REPAIR_ACK;
    else if (wOpcode == MSG_REPAIR_ALL_REQ)
        wAck = MSG_REPAIR_ALL_ACK;
    else
        BSAssertFail();
    __int64 nGoldBefore = ((CInstancePC*)m_pRecord)->RemainGold;
    WORD wResult = FindTarget(dwTargetID, &pNPC, TARGET_FILTER_REPAIR);
    if (wResult == 1)
    {
        if (pNPC->IsNPCNPC() != 1)
        {
            wResult = 3;
        }
        else
        {
            if (pMsg->GetOpcode() == MSG_REPAIR_REQ)
                wResult = ((CGObjNPCNPC*)pNPC)->OnRepairRequest(this, pMsg);
            else
                wResult = RepairAllStub();
            if (wResult == 1)
            {
                BackupData(0xC0, 0);
                CMsg* pAck = AllocMsgForPeer(wAck);
                BYTE byOk = 1;
                pAck->WriteBytes(&byOk, 1);
                SendMsgToPeer(pAck);
                __int64 nSpent = nGoldBefore - ((CInstancePC*)m_pRecord)->RemainGold;
                if (nSpent < 0)
                    BSAssertFail();
                GetSingleton_CLogBuilder()->LogItem(this, NULL, LOG_OP_REPAIR, 0xFE, 0xFE, 6,
                                                    -nSpent, NULL, NULL, 0);
                return;
            }
        }
    }
    pMsg->SkipRemaining();
    SendError(wAck, wResult);
}

// The NPC ID is read; a teleport NPC with the designate flag becomes the return point of the
// player (AppointedTeleport = its RefObjID) and {1} is answered.
void CGObjPC::OnDesignateReq(CMsg* pMsg)
{
    CGObjChar* pNPC = NULL;
    DWORD dwTargetID;
    *pMsg >> dwTargetID;
    WORD wResult = FindTarget(dwTargetID, &pNPC, TARGET_FILTER_DESIGNATE);
    if (wResult != 1)
    {
        pMsg->SkipRemaining();
        SendError(MSG_DESIGNATE_ACK, wResult);
        return;
    }
    const RefObjCommon* pRef = (const RefObjCommon*)pNPC->m_pRecord->m_pRefObj;
    std::set<BYTE>::const_iterator it = pRef->TeleportFlags.find(TELEPORT_FLAG_DESIGNATE);
    if (pNPC->IsTeleportGate() != 1 || it == pRef->TeleportFlags.end())
    {
        pMsg->SkipRemaining();
        SendError(MSG_DESIGNATE_ACK, 3);
        return;
    }
    int nRefObjID = (int)pNPC->GetRefObjID();
    CInstancePC* pRecord = (CInstancePC*)m_pRecord;
    // sub_51DB20 (GS43): the column setter of AppointedTeleport.
    if (nRefObjID != pRecord->AppointedTeleport)
        pRecord->SetColumn(&InstancePCData::AppointedTeleport, nRefObjID);
    CMsg* pAck = AllocMsgForPeer(MSG_DESIGNATE_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    SendMsgToPeer(pAck);
}

WORD CGObjPC::CheckTeleportLink(const RefTeleLink* pLink)
{
    std::vector<BYTE> vecTakeSlot;
    typedef std::vector<RefTeleLinkRestrict>::const_iterator RestrictIter;
    for (RestrictIter it = pLink->vecRestrict.begin(); it != pLink->vecRestrict.end(); ++it)
    {
        int nResult = 1;
        switch (it->Restrict)
        {
        case LINK_RESTRICT_LEVEL:
            {
                BYTE byLevel = GetLevel();
                if (byLevel < it->Data1 || byLevel > it->Data2)
                    nResult = LINK_ERROR_LEVEL;
            }
            break;
        case LINK_RESTRICT_NO_CART:
            if (IHaveCart() == 1)
                nResult = TELEPORT_ERROR_HAS_CART;
            break;
        case LINK_RESTRICT_STATE:
            if ((1 << m_pLifeState[0x0C]) & it->Data1)
                nResult = LINK_ERROR_STATE;
            break;
        case LINK_RESTRICT_HAS_ITEM:
        case LINK_RESTRICT_TAKE_ITEM:
            if (it->Data1)
            {
                const BYTE* pRef =
                    (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(it->Data1);
                if (!pRef)
                    nResult = TELEPORT_ERROR_INVALID;
                // A missing reference object is searched as NULL all the same.
                BYTE bySlot = 0xFF;
                m_Inventory.FindItemHasSameRefObj(INVENTORY_FIRST_BAG_SLOT,
                                               m_Inventory.m_nSize, (RefObjCommon*)pRef,
                                               &bySlot);
                if (bySlot == 0xFF)
                    nResult = LINK_ERROR_NO_ITEM;
                else if (it->Restrict == LINK_RESTRICT_TAKE_ITEM)
                    vecTakeSlot.push_back(bySlot);
            }
            break;
        case LINK_RESTRICT_NO_JOB:
            if (it->Data1 || it->Data2)
                BSAssertFail();
            else if (GetJobState() != JOB_STATE_NONE)
                nResult = LINK_ERROR_JOB;
            break;
        case LINK_RESTRICT_JOB_SUIT_CART:
            {
                CGItem* pSuit = m_Inventory.GetItem(INVENTORY_SLOT_JOB_SUIT);
                if (pSuit && pSuit->IsJobSuitType2() == 1 && IHaveCart() == 1)
                    nResult = TELEPORT_ERROR_HAS_CART;
            }
            break;
        }
        if (!pLink->RestrictBindMethod && (WORD)nResult != 1)
            return (WORD)nResult;
    }

    // The bind method 1 (any one of the restrictions) is not supported.
    if (pLink->RestrictBindMethod == 1)
    {
        BSAssertFail();
        return TELEPORT_ERROR_INVALID;
    }
    for (size_t i = 0; i < vecTakeSlot.size(); ++i)
    {
        DWORD dwCount = 1;
        if (!DelItem_EXT(0, vecTakeSlot[i], 1, (DWORD)&dwCount, 3, 0))
            return LINK_ERROR_NO_ITEM;
    }
    return 1;
}

void CGObjPC::OnTeleportRelayReq(CMsg* pMsg)
{
    DWORD dwTargetID;
    BYTE byKind = 0;
    DWORD dwKey = MAKELONG(1, 1);
    *pMsg >> dwTargetID;
    *pMsg >> byKind;

    CGObjChar* pNPC = CGame::FindObjectByID(dwTargetID);
    if (!pNPC)
        return;

    DWORD dwFilter = pNPC->IsNPCNPC() ? TELEPORT_FILTER_NPCNPC : TELEPORT_FILTER_OTHER;
    WORD wResult;
    if (GetTeleportState())
    {
        wResult = TELEPORT_ERROR_TELEPORTING;
    }
    else
    {
        wResult = FindTarget(dwTargetID, &pNPC, dwFilter);
        if (wResult == 1)
        {
            if (!pNPC->HasAnyInteraction_8_28_9_30())
            {
                wResult = TELEPORT_ERROR_FAILED;
            }
            else
            {
                BOOL bRelay = FALSE;
                switch (byKind)
                {
                case TELEPORT_KIND_TOWN:
                    bRelay = TRUE;
                    break;

                case TELEPORT_KIND_LINK:
                    {
                        DWORD dwLinkID;
                        *pMsg >> dwLinkID;
                        RefTeleLink* pLink = pNPC->FindTeleportLink(dwLinkID);
                        if (!pLink || !pLink->pTargetTeleport)
                        {
                            wResult = TELEPORT_ERROR_INVALID;
                            break;
                        }
                        DWORD dwFee = pLink->Fee;
                        if (GetMaxLevel() <= TELEPORT_FREE_LEVEL)
                            dwFee = 0;
                        if (GetMaxLevel() <= TELEPORT_FREE_LEVEL2)
                            dwFee = 0;
                        if (pNPC->HasFortressID())
                        {
                            DWORD dwGuildID = GetGuildID();
                            dwFee += (DWORD)pNPC->GetFortressTax(dwGuildID, dwFee);
                        }
                        if (((CInstancePC*)m_pRecord)->RemainGold < (__int64)dwFee)
                        {
                            pMsg->SkipRemaining();
                            wResult = TELEPORT_ERROR_NO_GOLD;
                            break;
                        }
                        if (!pLink->pTargetTeleport)
                            BSAssertFail();
                        Vector3 vPos;
                        DWORD dwRegion;
                        DWORD dwWorld = 0;
                        CGObjPC::GetTeleportPoint(pLink->pTargetTeleport, (WORD*)&dwRegion, &vPos,
                                                (WORD*)&dwWorld);
                        WORD wWorldID = (WORD)dwWorld;
                        // The siege test of the target world; its result is not used.
                        GetSingleton_CGameWorldMgr()->IsSiegeWorld(wWorldID);
                        CGameWorld* pWorld =
                            GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
                        if (!pWorld)
                        {
                            wResult = TELEPORT_ERROR_INVALID;
                            break;
                        }
                        DWORD dwInstance = 0;
                        DWORD dwEntry = pWorld->CheckEnter(this, 0);
                        if ((WORD)dwEntry == 1)
                        {
                            switch (pWorld->GetEntryKind(this, &dwInstance))
                            {
                            case 1:
                                dwKey = MAKELONG(*(const WORD*)pWorld->GetRef(),
                                                 (WORD)dwInstance);
                                bRelay = TRUE;
                                break;
                            case 3:
                                dwEntry = pWorld->CreateRelayEntry(this, &dwInstance);
                                if ((WORD)dwEntry == 1)
                                {
                                    dwKey = GameWorld_MakeKey(
                                        *(const WORD*)pWorld->GetRef(), (WORD)dwInstance);
                                    bRelay = TRUE;
                                }
                                else if ((WORD)dwEntry == 15)
                                {
                                    LogPrintf(0x2000000, "CREATE GAMEWORLD SUCCESSED!!!");
                                    return;
                                }
                                break;
                            case 30:
                                wResult = TELEPORT_ERROR_WORLD_REFUSED;
                                break;
                            default:
                                BSAssertFail();
                                wResult = TELEPORT_ERROR_INVALID;
                                break;
                            }
                            if (bRelay || (WORD)dwEntry == 1)
                                break;
                        }
                        GetSingleton_CGameWorldMgr()->ToErrorCode(&wResult, &dwEntry);
                    }
                    break;

                case TELEPORT_KIND_SPAWN:
                    {
                        BYTE byPoint = 0;
                        *pMsg >> byPoint;
                        DWORD dwSpawnKey = MAKELONG(1, 1);
                        DWORD dwRegion;
                        Vector3 vPos;
                        if (!pNPC->m_SpawnInfo.GetTarget(byPoint, this, (WORD*)&dwSpawnKey,
                                                        (WORD*)&dwRegion, &vPos))
                        {
                            wResult = TELEPORT_ERROR_INVALID;
                            break;
                        }
                        dwKey = dwSpawnKey;
                        bRelay = TRUE;
                    }
                    break;

                case TELEPORT_KIND_RETURN:
                    {
                        BYTE byPoint = pMsg->ReadForwardOnly<BYTE>();
                        if (byPoint != 2 && byPoint != 3)
                        {
                            wResult = TELEPORT_ERROR_INVALID;
                            break;
                        }
                        Vector3 vPos;
                        DWORD dwWorld = 0;
                        DWORD dwRegion = 0;
                        BOOL bFound = (byPoint == 2)
                            ? GetReturnPointA((WORD*)&dwRegion, &vPos,
                                                       (WORD*)&dwWorld)
                            : GetReturnPointB((WORD*)&dwRegion, &vPos,
                                                       (WORD*)&dwWorld);
                        if (!bFound)
                        {
                            wResult = TELEPORT_ERROR_INVALID;
                            break;
                        }
                        if ((WORD)dwRegion == 0)
                        {
                            wResult = TELEPORT_ERROR_NO_RETURN_POINT;
                            break;
                        }
                        dwKey = GameWorld_MakeKey((WORD)dwWorld, 1);
                        bRelay = TRUE;
                    }
                    break;

                default:
                    wResult = TELEPORT_ERROR_UNKNOWN_KIND;
                    break;
                }

                if (bRelay)
                {
                    CMsg* pRelay = g_pBSNet->AllocMsg(FALSE);
                    pRelay->SetOpcode(MSG_SM_TELEPORT_RELAY);
                    BYTE byRelayKind = SM_TELEPORT_RELAY_KIND;
                    pRelay->WriteBytes(&byRelayKind, 1);
                    DWORD dwJID = GetJID();
                    pRelay->WriteBytes(&dwKey, 4);
                    pRelay->WriteBytes(&dwJID, 4);
                    pRelay->CopyPayloadFrom(pMsg, 0);
                    CMainProcess::SendToShardManager(pRelay);
                    // BUG(GS-831): the relayed request falls through to the failure answer
                    // with the error 1 (the result of the target search).
                }
            }
        }
    }
    pMsg->SkipRemaining();
    SendError(MSG_TELEPORT_ANSWER, wResult);
}

void CGObjPC::OnTeleportCancelReq(CMsg* /*pMsg*/)
{
    if (!GetTeleportState())
    {
        SendError(MSG_TELEPORT_CANCEL_ANSWER, 6);
        return;
    }
    AJStateChanger* pJob = (AJStateChanger*)m_AsyncJobMgr.FindJob(AJ_STATE_TELEPORT);
    if (!pJob || pJob->m_nTarget != AJ_TARGET_SLOT183)
    {
        m_AsyncJobMgr.RemoveJob(AJ_STATE_TELEPORT, AJ_STATE_TELEPORT, 0);
        SetTeleportState(0, 0, 0xFF, 0.0f, 0);
    }
}

WORD CGObjPC::CheckPartyMaster()
{
    if (QB_IsBlocked(QB_BLOCK_PARTY))
        return PARTY_ERROR_BLOCKED;
    BYTE* pState = StateBlock();
    if (pState[4] == 1)
        return PARTY_ERROR_STATE;
    if (GetLifeState() != LIFE_STATE_ALIVE)
        return PARTY_ERROR_STATE;
    pState = StateBlock();
    BYTE byTrade = pState[7];
    if (byTrade && byTrade != 4 && pState[6])
        return PARTY_ERROR_STATE;
    if (GetLevel() < PARTY_MIN_LEVEL)
        return PARTY_ERROR_LEVEL;
    if (m_pParty)
        BSAssertFail();
    return 1;
}

WORD CGObjPC::CheckPartyInvitee(CGObjPC* pTarget)
{
    if (pTarget->StateBlock()[4] == 1)
        return PARTY_ERROR_BUSY;
    if (pTarget->GetLifeState() != LIFE_STATE_ALIVE &&
        pTarget->GetLifeState() != LIFE_STATE_DEAD)
        return PARTY_ERROR_INVALID;
    if (pTarget->m_pParty)
    {
        DWORD dwInviterParty = GetPartyID();
        return pTarget->GetPartyID() != dwInviterParty ? PARTY_ERROR_OTHER_PARTY
                                                            : PARTY_ERROR_IN_PARTY;
    }
    if (pTarget->m_dwPartyMatchingID)
        return PARTY_ERROR_STALL;
    BYTE* pState = pTarget->StateBlock();
    if (pState[7] || pState[6])
        return PC_CheckTradeState(pState[7]);
    if (pTarget->IsInNoPartyWorld())
    {
        GOBJ_POSITION pos;
        DWORD dwWorld = *(const DWORD*)pTarget->GetWorldID(&pos);
        CBattleArenaInfo* pArena = GetSingleton_CBattleArenaManager()->FindArena(dwWorld);
        if (pArena)
        {
            BYTE byInviterTeam = pArena->GetTeam(GetJID());
            if (pArena->GetTeam(pTarget->GetJID()) != byInviterTeam)
                return PARTY_ERROR_ARENA_TEAM;
        }
    }
    return 1;
}

WORD CGObjPC::CheckPartyMatchingForm()
{
    if (StateBlock()[4] == 1 || GetLifeState() != LIFE_STATE_ALIVE)
        return PARTY_ERROR_STATE;
    if (StateBlock()[0x13])
        return PARTY_ERROR_STATE_13;
    if (GetJobState() != JOB_STATE_NONE && !lstrlenA(GetNickName()))
        return 5;
    BYTE byTrade = StateBlock()[7];
    if (byTrade && byTrade != 2)
        return PARTY_ERROR_JOB;
    CParty* pParty = m_pParty;
    if (pParty)
    {
        if (GetJID() != pParty->GetMasterJID())
            return PARTY_ERROR_NOT_MASTER;
    }
    else if (GetLevel() < PARTY_MIN_LEVEL)
    {
        return PARTY_ERROR_LEVEL;
    }
    return IsInNoPartyWorld() ? PARTY_ERROR_WORLD : 1;
}

WORD CGObjPC::CheckPartyMatchingMaster()
{
    if (StateBlock()[4] == 1 || GetLifeState() != LIFE_STATE_ALIVE)
        return PARTY_ERROR_STATE;
    CParty* pParty = m_pParty;
    if (pParty && GetJID() != pParty->GetMasterJID())
        return PARTY_ERROR_NOT_MASTER;
    return m_dwPartyMatchingID ? 1 : PARTY_ERROR_NO_MATCHING;
}

WORD CGObjPC::CheckPartyMatchingEntry()
{
    if (StateBlock()[4] == 1 || GetLifeState() != LIFE_STATE_ALIVE)
        return PARTY_ERROR_STATE;
    return m_dwPartyMatchingID ? 1 : PARTY_ERROR_NO_MATCHING;
}

WORD CGObjPC::CheckPartyMatchingJoin()
{
    if (StateBlock()[4] == 1)
        return PARTY_ERROR_BUSY;
    if (GetLifeState() != LIFE_STATE_ALIVE && GetLifeState() != LIFE_STATE_DEAD)
        return PARTY_ERROR_INVALID;
    if (m_pParty)
        return PARTY_ERROR_IN_PARTY;
    BYTE* pState = StateBlock();
    if (!pState[7] && !pState[6])
        return IsInNoPartyWorld() ? PARTY_ERROR_WORLD : 1;
    return PC_CheckTradeState(pState[7]);
}

void CGObjPC::OnPartyCreateReq(CMsg* pMsg)
{
    WORD wResult = CheckPartyMaster();
    if (wResult != 1)
    {
        pMsg->SkipRemaining();
        SendError(MSG_PARTY_CREATE_ACK, wResult);
        return;
    }
    DWORD dwTargetID;
    BYTE byType;
    *pMsg >> dwTargetID;
    *pMsg >> byType;
    if (dwTargetID == m_dwGameID)
        return;
    CGObjChar* pTarget = NULL;
    wResult = FindTarget(dwTargetID, &pTarget, TARGET_FILTER_PARTY);
    if (wResult == 1)
    {
        if (!pTarget->IsPC())
            wResult = PARTY_ERROR_INVALID;
        else
        {
            wResult = CheckPartyInvitee((CGObjPC*)pTarget);
            if (wResult == 1)
            {
                GetSingleton_CPartyManager();
                wResult = CPartyManager::InviteToNewParty(this, (CGObjPC*)pTarget, byType);
                if (wResult == 1)
                    return;
            }
        }
    }
    pMsg->SkipRemaining();
    SendError(MSG_PARTY_CREATE_ACK, wResult);
}

void CGObjPC::LeaveParty(int nMode)
{
    if (!m_pParty)
        return;
    GetSingleton_CPartyManager();
    CPartyManager::RemoveMember(GetJID(), m_pParty, (BYTE)nMode);
    SetParty(NULL);
}

void CGObjPC::OnPartyInviteReq(CMsg* pMsg)
{
    DWORD dwTargetID;
    *pMsg >> dwTargetID;
    CParty* pParty = m_pParty;
    if (!pParty)
        return;
    if (GetJID() != pParty->GetMasterJID() &&
        !(pParty->GetFlags() & PARTY_FLAG_ANY_INVITES))
        return;
    if (dwTargetID == m_dwGameID)
        return;
    BOOL bFull = (pParty->GetFlags() & PARTY_FLAG_SHARE_EXP)
        ? pParty->GetMemberCount() == 8
        : pParty->GetMemberCount() == 4;
    if (bFull)
    {
        if (pParty->GetFlags() & PARTY_FLAG_SHARE_EXP)
            SendError(MSG_PARTY_INVITE_ACK, PARTY_ERROR_FULL_EXP);
        else
            SendError(MSG_PARTY_INVITE_ACK, PARTY_ERROR_FULL);
        return;
    }
    CGObjChar* pTarget = NULL;
    WORD wResult = FindTarget(dwTargetID, &pTarget, TARGET_FILTER_PARTY);
    if (wResult == 1 && !pTarget->IsPC())
        wResult = PARTY_ERROR_INVALID;
    if (wResult == 1)
        wResult = CheckPartyInvitee((CGObjPC*)pTarget);
    if (wResult != 1)
    {
        SendError(MSG_PARTY_INVITE_ACK, wResult);
        return;
    }
    BYTE byFlags = m_pParty->GetFlags();
    GetSingleton_CPartyManager();
    wResult = CPartyManager::InviteToParty(this, (CGObjPC*)pTarget, byFlags);
    if (wResult != 1)
    {
        pMsg->SkipRemaining();
        // BUG(GS-833): the refusal of the party manager goes out with the opcode of the
        // party creation answer.
        SendError(MSG_PARTY_CREATE_ACK, wResult);
    }
}

void CGObjPC::OnPartyKickReq(CMsg* pMsg)
{
    DWORD dwJID;
    *pMsg >> dwJID;
    if (!m_pParty)
        return;
    if (GetJID() != m_pParty->GetMasterJID())
        return;
    if (dwJID == GetJID())
        return;
    GetSingleton_CPartyManager();
    CPartyManager::RemoveMember(dwJID, m_pParty, (BYTE)PARTY_LEAVE_KICKED);
}

void CGObjPC::OnPartyMatchingReqA(CMsg* pMsg)
{
    GetSingleton_CPartyManager();
    WORD wResult = CPartyManager::RequestMatchingList(pMsg, this);
    if (wResult != 1)
    {
        pMsg->SkipRemaining();
        SendError(MSG_PARTY_MATCHING_A_ACK, wResult);
    }
}

void CGObjPC::OnPartyMatchingReqB(CMsg* pMsg)
{
    GetSingleton_CPartyManager();
    WORD wResult = CPartyManager::RequestMatchingJoin(pMsg, this);
    if (wResult != 1)
    {
        pMsg->SkipRemaining();
        SendError(MSG_PARTY_MATCHING_B_ACK, wResult);
    }
}

void CGObjPC::OnPartyMatchingRelayReq(CMsg* pMsg)
{
    if (GetPartyID())
    {
        GetSingleton_CGame();
        GameMsg_SendBC00(pMsg, MSG_PARTY_MATCHING_B_ACK);
        return;
    }
    DWORD dw1;
    DWORD dw2;
    BYTE byWithInfo;
    *pMsg >> dw1;
    *pMsg >> dw2;
    *pMsg >> byWithInfo;
    CMsg* pRelay = g_pBSNet->AllocMsg(FALSE);
    pRelay->SetOpcode(pMsg->GetOpcode());
    pRelay->WriteBytes(&dw1, 4);
    pRelay->WriteBytes(&dw2, 4);
    pRelay->WriteBytes(&byWithInfo, 1);
    if (byWithInfo == 1)
    {
        sPartyMember member;
        member.FillFromPC(this);
        member.m_Info.Write(pRelay, PARTY_MEMBER_ALL);
        // sub_5BAE40: the member is cleared before its destructor (the player keeps his party).
        member.Clear();
    }
    if (pMsg->GetUnreadSize())
        pRelay->CopyPayloadFrom(pMsg, 1);
    GetSingleton_CGame();
    GameMsg_SendBC00(pRelay, MSG_PARTY_MATCHING_B_ACK);
    pRelay->SkipRemaining();
    g_pBSNet->ReleaseMsg(pRelay);
}

WORD CGObjPC::CheckGuildCreate(DWORD* pdwPenalty)
{
    if (m_pLifeState[4] == 1)
        return GUILD_ERROR_STATE;
    if (GetLifeState() != 1)
        return GUILD_ERROR_DEAD;
    if (GetLevel() < GUILD_MIN_LEVEL)
        return GUILD_ERROR_LEVEL;
    if (((CInstancePC*)m_pRecord)->RemainGold < GUILD_CREATE_GOLD)
        return GUILD_ERROR_GOLD;
    if (GetJobState() != JOB_STATE_NONE)
        return GUILD_ERROR_JOB;
    CTimedJob* pEntry =
        m_TimedJobMgr.FindJobWithID(TIMED_JOB_PENALTY, TIMED_JOB_GUILD_PENALTY);
    if (!pEntry)
        return m_pGuildMember ? GUILD_ERROR_IN_GUILD : 1;
    // CDateTime::GetCurrent (0x4B51D0), CDateTime(__time32_t) (IDA's CTJ_PenaltyKeeper::
    // SetField_0x24), CDateTime::operator- (sub_975530): the seconds from now to the end.
    CDateTime now = CDateTime::GetCurrent();
    CDateTime end(pEntry->GetTimeToKeep());
    int nSpan = (int)(end - now).GetTotalSeconds();
    *pdwPenalty = nSpan < 0 ? 0 : nSpan;
    return GUILD_ERROR_PENALTY;
}

WORD CGObjPC::CheckGuildInvitee(CGObjPC* pInviter)
{
    BYTE* pState = m_pLifeState;
    if (pState[4] == 1 || pState[6])
        return GUILD_ERROR_BUSY;
    if (GetLifeState() != 1)
        return GUILD_ERROR_INVALID;
    if (m_TimedJobMgr.HasJobWithID(TIMED_JOB_PENALTY, TIMED_JOB_GUILD_PENALTY) == 1)
        return GUILD_ERROR_JOIN_PENALTY;
    if (m_pGuildMember)
    {
        DWORD dwInviterGuild = pInviter->GetGuildID();
        return GetGuildID() != dwInviterGuild ? GUILD_ERROR_IN_GUILD
                                                            : GUILD_ERROR_SAME_GUILD;
    }
    return GetJobState() != JOB_STATE_NONE ? GUILD_ERROR_TARGET_JOB : 1;
}

void CGObjPC::OnGuildCreateReq(CMsg* pMsg)
{
    DWORD dwPenalty = 0;
    WORD wResult = CheckGuildCreate(&dwPenalty);
    if (wResult == GUILD_ERROR_PENALTY)
    {
        pMsg->SkipRemaining();
        CMsg* pAck = AllocMsgForPeer(MSG_GUILD_CREATE_ACK);
        BYTE byResult = 2;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&wResult, 2);
        pAck->WriteBytes(&dwPenalty, 4);
        SendMsgToPeer(pAck);
        return;
    }
    if (wResult != 1)
    {
        SendRefused(this, pMsg, MSG_GUILD_CREATE_ACK, wResult);
        return;
    }
    DWORD dwNPCID = pMsg->ReadForwardOnly<DWORD>();
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwNPCID) != 1 ||
        !pNPC->HasInteraction(NPC_INTERACTION_GUILD))
    {
        SendError(MSG_GUILD_CREATE_ACK, GUILD_ERROR_INVALID);
        return;
    }
    std::string strName;
    *pMsg >> strName;
    if (strName.size() - 2 > 10)
    {
        SendRefused(this, pMsg, MSG_GUILD_CREATE_ACK, GUILD_ERROR_NAME_LENGTH);
        return;
    }
    std::string strResult;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strResult) == 1)
    {
        SendError(MSG_GUILD_CREATE_ACK, GUILD_ERROR_INVALID);
        return;
    }
    GetSingleton_CGuildManager();
    wResult = CGuildManager::CreateGuild(this, &strName);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_GUILD_CREATE_ACK, wResult);
}

void CGObjPC::OnGuildInviteReq(CMsg* pMsg)
{
    DWORD dwTargetID;
    *pMsg >> dwTargetID;
    CGuildCommon* pGuild = Guild();
    if (!pGuild)
        return;
    if (!CGuild::HasPermission(CharID(), pGuild, GUILD_PERMISSION_INVITE))
    {
        SendError(MSG_GUILD_INVITE_ACK, GUILD_ERROR_PERMISSION);
        return;
    }
    if (dwTargetID == m_dwGameID)
        return;
    if (pGuild->IsMemberCountFull())
    {
        SendError(MSG_GUILD_INVITE_ACK, GUILD_ERROR_FULL);
        return;
    }
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        DWORD dwGuildID = GetGuildID();
        if (!GetSingleton_CSiegeFortressMgr()->Sub635470(dwGuildID))
        {
            SendError(MSG_GUILD_INVITE_ACK, GUILD_ERROR_SIEGE_INVITE);
            return;
        }
    }
    CGObjChar* pTarget = NULL;
    WORD wResult = FindTarget(dwTargetID, &pTarget, TARGET_FILTER_PLAYER);
    if (wResult == 1)
    {
        if (!pTarget->IsPC())
        {
            wResult = GUILD_ERROR_INVALID;
        }
        else
        {
            wResult = ((CGObjPC*)pTarget)->CheckGuildInvitee(this);
            if (wResult == 1)
            {
                GetSingleton_CGuildManager();
                wResult = CGuildManager::Invite(this, (CGObjPC*)pTarget, Guild());
                if (wResult == 1)
                    return;
                pMsg->SkipRemaining();
            }
        }
    }
    SendError(MSG_GUILD_INVITE_ACK, wResult);
}

void CGObjPC::OnGuildLeaveReq(CMsg* pMsg)
{
    if (!m_pGuildMember)
        return;
    if (!PC_PassesSiegeGuild(GetGuildID()))
    {
        SendRefused(this, pMsg, MSG_GUILD_LEAVE_ACK, GUILD_ERROR_SIEGE_LEAVE);
        return;
    }
    DWORD dwNPCID;
    *pMsg >> dwNPCID;
    CGObjChar* pNPC = NULL;
    if (FindTarget(dwNPCID, &pNPC, TARGET_FILTER_NPC) != 1)
    {
        SendError(MSG_GUILD_LEAVE_ACK, GUILD_ERROR_INVALID);
        return;
    }
    // The master cannot leave (no answer).
    if (Guild()->IsMemberMaster(CharID()) == 1)
        return;
    GuildMember* pMember = Guild()->FindMember(CharID());
    if (!pMember)
        return;
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RemoveMember(this, pMember, GUILD_REMOVE_LEAVE);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_GUILD_LEAVE_ACK, wResult);
}

void CGObjPC::OnGuildKickReq(CMsg* pMsg)
{
    CGuildCommon* pGuild = Guild();
    if (!pGuild)
        return;
    if (!CGuild::HasPermission(CharID(), pGuild, GUILD_PERMISSION_KICK))
    {
        SendError(MSG_GUILD_KICK_ACK, GUILD_ERROR_PERMISSION);
        return;
    }
    std::string strName;
    *pMsg >> strName;
    GuildMember* pMember = CGuild::FindMemberByName(strName.c_str(), Guild());
    if (!pMember)
        return;
    if (!PC_PassesSiegeGuild(GetGuildID()))
    {
        SendRefused(this, pMsg, MSG_GUILD_KICK_ACK, GUILD_ERROR_SIEGE_KICK);
        return;
    }
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RemoveMember(this, pMember, GUILD_REMOVE_KICK);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_GUILD_KICK_ACK, wResult);
}

void CGObjPC::OnGuildDisbandReq(CMsg* pMsg)
{
    if (!m_pGuildMember)
        return;
    // BUG(GS-834): the refusals before the NPC check go out with the opcode of the kick answer.
    if (!Guild()->IsMemberMaster(CharID()))
    {
        SendError(MSG_GUILD_KICK_ACK, GUILD_ERROR_PERMISSION);
        return;
    }
    if (CGuild::HasFortress(Guild()))
    {
        SendRefused(this, pMsg, MSG_GUILD_KICK_ACK, GUILD_ERROR_DISBAND);
        return;
    }
    // Without the siege test of the other requests: sub_635470 decides alone.
    CSiegeFortressMgr* pSiegeMgr = GetSingleton_CSiegeFortressMgr();
    if (!pSiegeMgr->Sub635470(GetGuildID()))
    {
        SendRefused(this, pMsg, MSG_GUILD_KICK_ACK, GUILD_ERROR_SIEGE_DISBAND);
        return;
    }
    DWORD dwNPCID = pMsg->ReadForwardOnly<DWORD>();
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwNPCID) != 1 ||
        !pNPC->HasInteraction(NPC_INTERACTION_GUILD))
    {
        SendError(MSG_GUILD_DISBAND_ACK, GUILD_ERROR_INVALID);
        return;
    }
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestDisband(this);    // sub_5C6870 (0x51545c)
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_GUILD_DISBAND_ACK, wResult);
}

BOOL CGObjPC::IsTradeCloseError(WORD wError)
{
    return wError == 2 || wError == 3 || wError == 5 || wError == 0x181B || wError == 0x1825 ||
           wError == 0x181F || wError == 0x1820 || wError == 0x1823 || wError == 0x1841 ||
           wError == 0x1811 || wError == 0x181C;
}

void CGObjPC::OnTradeReq(CMsg* pMsg)
{
    if (NotifyIfBlocked(1) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    if (QB_IsBlocked(QB_BLOCK_TRADE))
    {
        SendRefused(this, pMsg, MSG_TRADE_REQUEST_ACK, TRADE_ERROR_BLOCKED);
        return;
    }
    this->vf426();
    DWORD dwTargetID;
    *pMsg >> dwTargetID;
    if (dwTargetID == m_dwGameID)
    {
        SendRefused(this, pMsg, MSG_TRADE_REQUEST_ACK, 3);
        return;
    }
    CGObjChar* pTarget = CGame::FindObjectByID(dwTargetID);
    if (!pTarget || !pTarget->IsPC())
    {
        SendRefused(this, pMsg, MSG_TRADE_REQUEST_ACK, 3);
        return;
    }
    if (!CanStartTrade())
    {
        BYTE* pState = m_pLifeState;
        if (GetLifeState() != 1 || pState[7] == 1)
        {
            SendRefused(this, pMsg, MSG_TRADE_REQUEST_ACK, TRADE_ERROR_CANNOT);
            return;
        }
        BYTE byState = pState[6];
        if (byState == 2 || byState == 7)
        {
            SendRefused(this, pMsg, MSG_TRADE_REQUEST_ACK, TRADE_ERROR_STALL);
            return;
        }
        if (byState != 1)
        {
            SendRefused(this, pMsg, MSG_TRADE_REQUEST_ACK, TRADE_ERROR_CANNOT);
            return;
        }
        // A trade is running already: with the same player nothing happens, another trade is
        // cancelled first (its answer read from a message of its own).
        if (!m_dwTradeID)
            BSAssertFail();
        DWORD dwTradeID = m_dwTradeID;
        if (GetSingleton_CTradeMgr()->IsParticipant(dwTradeID, dwTargetID) == 1)
            return;
        CMsg msgCancel;
        OnTradeCancelReq(&msgCancel);
    }

    Vector3 vTo;
    vTo.x = GetPlacePos()->x;
    vTo.y = GetPlacePos()->y;
    vTo.z = GetPlacePos()->z;
    Vector3 vFrom;
    vFrom.x = pTarget->GetPlacePos()->x;
    vFrom.y = pTarget->GetPlacePos()->y;
    vFrom.z = pTarget->GetPlacePos()->z;
    WORD wRegion;
    WORD wTargetRegion;
    const WORD* pRegion = GetRegionID(&wRegion);
    const WORD* pTargetRegion = pTarget->GetRegionID(&wTargetRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pTargetRegion, pRegion);
    if (!(vOffset.Length() < TRADE_MAX_DISTANCE))
    {
        SendRefused(this, pMsg, MSG_TRADE_REQUEST_ACK, 4);
        return;
    }
    DWORD dwTradeID = 0;
    WORD wResult = GetSingleton_CTradeMgr()->OpenTradeSession(this, dwTargetID, &dwTradeID);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_TRADE_REQUEST_ACK, wResult);
}

void CGObjPC::OnTradeConfirmReq(CMsg* pMsg)
{
    this->vf426();
    WORD wResult = GetSingleton_CTradeMgr()->ConfirmTrade(this);
    FinishTradeStep(pMsg, MSG_TRADE_CONFIRM_ACK, wResult);
}

void CGObjPC::OnTradeExchangeReq(CMsg* pMsg)
{
    this->vf426();
    WORD wResult = GetSingleton_CTradeMgr()->Exchange(this);
    FinishTradeStep(pMsg, MSG_TRADE_EXCHANGE_ACK, wResult);
}

void CGObjPC::OnTradeCancelReq(CMsg* pMsg)
{
    DWORD dwTradeID = m_dwTradeID;
    WORD wResult = GetSingleton_CTradeMgr()->CloseTradeSession(m_dwGameID, dwTradeID,
                                                               TRADE_ERROR_CANCELLED);
    if (wResult == 1)
        SendOk(this, MSG_TRADE_CANCEL_ACK);
    else
        SendRefused(this, pMsg, MSG_TRADE_CANCEL_ACK, wResult);
}

void CGObjPC::OnMasteryReq(CMsg* pMsg)
{
    DWORD dwMasteryID;
    BYTE byValue;
    *pMsg >> dwMasteryID;
    *pMsg >> byValue;
    if (m_SkillBlock.RaiseMastery(dwMasteryID, byValue) == 1)
        NotifyRelations(NOTIFY_SKILLS);
}

void CGObjPC::OnBerserkReq(CMsg* pMsg)
{
    BYTE byKind;
    *pMsg >> byKind;
    if (GetBodyMode() == BODY_MODE_BERSERK)
    {
        SendError(MSG_BERSERK_ACK, 4);
        return;
    }
    if (byKind == 0)
    {
        SendError(MSG_BERSERK_ACK, 3);
        return;
    }
    if (byKind == 1)
    {
        DWORD dwType = SkillBlock_GetRunningSkillType(&m_SkillBlock);
        if (dwType == 1 || dwType == 2 || dwType == 3 || dwType == 4)
        {
            SendError(MSG_BERSERK_ACK, 5);
            return;
        }
        if (GetBodyMode() == BODY_MODE_6 || GetBodyMode() == BODY_MODE_7)
        {
            SendError(MSG_BERSERK_ACK, 5);
            return;
        }
        if (GetBodyMode() == BODY_MODE_1)
        {
            SendError(MSG_BERSERK_ACK, 3);
            return;
        }
    }
    if (((CInstancePC*)m_pRecord)->RemainHwanCount < BERSERK_GAUGE_FULL)
    {
        SendError(MSG_BERSERK_ACK, 1);
        return;
    }
    if (GetBodyMode() == BODY_MODE_3 || GetBodyMode() == BODY_MODE_4)
    {
        SendError(MSG_BERSERK_ACK, 3);
        return;
    }
    if (byKind != 1)
    {
        BSAssertFail();
        SetBodyMode(byKind, 0xFF, 0.0f, 0);
        return;
    }
    m_SkillBlock.EndBuffsByFlags(4, NULL);
    AddHwanCount(-5, 0);
    float fTime = m_Param.GetValue(PARAM_BERSERK_TIME);
    float fBonus = m_Param.GetValue(PARAM_BERSERK_TIME_BONUS);
    if (fBonus >= 0.0f && (fBonus >= 100.0 || fBonus != 0.0f))
        fTime = m_Param.GetValue(PARAM_BERSERK_TIME_BONUS) + fTime;
    SetBodyMode(1, 0, fTime, 0);
}

BOOL CGObjPC::IsFMarketAllowed()
{
    void* pController = m_WorldContext.m_pController;
    if (!pController)
    {
        BSAssertFail();
        return FALSE;
    }
    return static_cast<CWorldContextController*>(pController)->IsFreeForJobMode(this);
}

BOOL CGObjPC::IsFMarketOwner()
{
    CFleaMarket* pMarket = GetStall();
    return pMarket && StateBlock()[6] == FMARKET_STATE_OWNER &&
           pMarket->m_pOwner == this;
}

WORD CGObjPC::CanEnterFMarket(CGObjPC* pVisitor)
{
    CFleaMarket* pMarket = GetStall();
    if (pMarket && IsFMarketOwner())
        return pMarket->CanEnter(pVisitor);
    return 3;
}

void CGObjPC::CloseOwnFMarket(WORD wError)
{
    if (!IsFMarketOwner())
        return;
    GetSingleton_CFMarketManager()->Close(m_dwGameID, wError);
    StateBlock()[6] = FMARKET_STATE_NONE;
    DWORD dwKind;
    __int64 nValue = 0;
    switch (wError)
    {
    case FMARKET_CLOSE_LEAVE_WORLD:
        dwKind = 2;
        break;
    case FMARKET_CLOSE_BY_OWNER:
        dwKind = 1;
        break;
    case FMARKET_CLOSE_SOLD_OUT:
        dwKind = 4;
        break;
    default:
        dwKind = 0;
        nValue = wError;
        break;
    }
    GetSingleton_CLogBuilder()->LogItem(this, NULL, LOG_OP_FMARKET_CLOSE, 0xFF, 0xFF, dwKind,
                                        nValue, NULL, NULL, 0);
}

void CGObjPC::SetFMarket(CFleaMarket* pMarket, BOOL bOwner)
{
    m_pStall = pMarket;
    if (pMarket)
    {
        if (bOwner == 1)
        {
            StateBlock()[6] = FMARKET_STATE_OWNER;
            m_Inventory.ProtectItemsFromPenaltyDrop(1);
        }
        else
        {
            StateBlock()[6] = FMARKET_STATE_VISITOR;
        }
    }
    else
    {
        if (bOwner == 1)
            m_Inventory.ProtectItemsFromPenaltyDrop(0);
        StateBlock()[6] = FMARKET_STATE_NONE;
    }
}

void CGObjPC::LeaveFMarket()
{
    CFleaMarket* pMarket = GetStall();
    if (!pMarket)
        return;
    pMarket->RemoveParticipant(this);
    SetFMarket(NULL, StateBlock()[6] == FMARKET_STATE_OWNER);
}

void CGObjPC::OnFMarketOpenReq(CMsg* pMsg)
{
    if (NotifyIfBlocked(1) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    if (QB_IsBlocked(QB_BLOCK_FMARKET))
    {
        SendRefused(this, pMsg, MSG_FMARKET_OPEN_ACK, FMARKET_ERROR_BLOCKED);
        return;
    }
    if (!IsFMarketAllowed())
    {
        SendRefused(this, pMsg, MSG_FMARKET_OPEN_ACK, FMARKET_ERROR_NOT_HERE);
        return;
    }
    BYTE* pState = StateBlock();
    if (pState[0x0E])
    {
        SendRefused(this, pMsg, MSG_FMARKET_OPEN_ACK, FMARKET_ERROR_RIDING);
        return;
    }
    if (pState[0x0C] == 2)
    {
        SendRefused(this, pMsg, MSG_FMARKET_OPEN_ACK, FMARKET_ERROR_STATE_C);
        return;
    }
    if (GetJobState() != JOB_STATE_NONE)
    {
        SendRefused(this, pMsg, MSG_FMARKET_OPEN_ACK, FMARKET_ERROR_JOB);
        return;
    }
    if (GetMotionState() == MOTION_STATE_SIT)
        ChangeMotion(MOTION_STATE_SIT);
    this->vf426();
    CFleaMarket* pMarket = NULL;
    WORD wResult = GetSingleton_CFMarketManager()->Open(this, pMsg, &pMarket);
    if (wResult != 1)
    {
        SendRefused(this, pMsg, MSG_FMARKET_OPEN_ACK, wResult);
        return;
    }
    SetFMarket(pMarket, 1);
    SendOk(this, MSG_FMARKET_OPEN_ACK);
    GetSingleton_CLogBuilder()->LogItem(this, NULL, LOG_OP_FMARKET_OPEN, 0xFF, 0xFF, 0, 0, NULL,
                                        NULL, 0);
}

void CGObjPC::OnFMarketChangeReq(CMsg* pMsg)
{
    if (!IsFMarketOwner())
    {
        SendRefused(this, pMsg, MSG_FMARKET_CHANGE_ACK, FMARKET_ERROR_CLOSED);
        return;
    }
    CMsg* pAns = GameMsg_Alloc(MSG_FMARKET_CHANGE_ACK);
    CFleaMarket* pMarket = GetStall();
    WORD wResult = pMarket->OnChangeRequest(pMsg, pAns);
    if (wResult == 1)
    {
        pMarket->BroadcastToParticipants(pAns);
        return;
    }
    pMsg->SkipRemaining();
    g_pBSNet->ReleaseMsg(pAns);
    SendError(MSG_FMARKET_CHANGE_ACK, wResult);
}

void CGObjPC::OnSkippedReq(CMsg* pMsg)
{
    pMsg->SkipRemaining();
}

void CGObjPC::OnFMarketEnterReq(CMsg* pMsg)
{
    if (NotifyIfBlocked(1) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    if (QB_IsBlocked(QB_BLOCK_FMARKET))
    {
        // BUG(GS-832): the refusal goes out with the opcode of the open answer.
        SendRefused(this, pMsg, MSG_FMARKET_OPEN_ACK, FMARKET_ERROR_BLOCKED2);
        return;
    }
    DWORD dwTargetID = 0;
    CGObjChar* pTarget = NULL;
    WORD wResult;
    if (!IsFMarketAllowed())
    {
        wResult = FMARKET_ERROR_NOT_HERE;
    }
    else
    {
        *pMsg >> dwTargetID;
        wResult = FindTarget(dwTargetID, &pTarget, TARGET_FILTER_FMARKET);
        if (wResult == 1)
        {
            Vector3 vTo;
            vTo.x = pTarget->GetPlacePos()->x;
            vTo.y = pTarget->GetPlacePos()->y;
            vTo.z = pTarget->GetPlacePos()->z;
            Vector3 vFrom;
            vFrom.x = GetPlacePos()->x;
            vFrom.y = GetPlacePos()->y;
            vFrom.z = GetPlacePos()->z;
            WORD wTargetRegion;
            WORD wRegion;
            const WORD* pTargetRegion = pTarget->GetRegionID(&wTargetRegion);
            const WORD* pRegion = GetRegionID(&wRegion);
            Vector3 vOffset;
            RegionID::GetOffset(&vOffset, &vTo, &vFrom, pRegion, pTargetRegion);
            CGObjPC* pOwner = (CGObjPC*)pTarget;
            if (vOffset.Length() > FMARKET_MAX_DISTANCE)
            {
                wResult = 4;
            }
            else if (!pTarget->IsPC())
            {
                wResult = 3;
            }
            else if (!pOwner->IsFMarketOwner() ||
                     pOwner->CanEnterFMarket(this) != 1)
            {
                wResult = FMARKET_ERROR_CLOSED;
            }
            else
            {
                this->vf426();
                if (StateBlock()[6] || m_pStall)
                    BSAssertFail();
                CFleaMarket* pMarket = pOwner->GetStall();
                if (!pMarket)
                    BSAssertFail();
                wResult = pMarket->AddParticipant(this);
                if (wResult == 1)
                {
                    SetFMarket(pMarket, 0);
                    CMsg* pAck = AllocMsgForPeer(MSG_FMARKET_ENTER_ACK);
                    BYTE byOk = 1;
                    pAck->WriteBytes(&byOk, 1);
                    pMarket->WriteInfo(pAck, this);
                    SendMsgToPeer(pAck);
                    return;
                }
            }
        }
    }
    SendRefused(this, pMsg, MSG_FMARKET_ENTER_ACK, wResult);
}

void CGObjPC::OnFMarketLeaveReq(CMsg* /*pMsg*/)
{
    if (StateBlock()[6] != FMARKET_STATE_VISITOR)
    {
        SendError(MSG_FMARKET_LEAVE_ACK, FMARKET_ERROR_NOT_IN);
        Disconnect(4);
        return;
    }
    if (!m_pStall)
    {
        SendError(MSG_FMARKET_LEAVE_ACK, FMARKET_ERROR_NOT_IN);
        return;
    }
    LeaveFMarket();
    SendOk(this, MSG_FMARKET_LEAVE_ACK);
}

// sub_5165F0 (player in eax; part 42): the character of the publisher the first own relation of
// the player observes (the selected target), NULL when it observes none. A player without
// relations asserts twice and crashes on the NULL relation.
CGObj* CGObjChar::GetFirstTarget(CGObjPC* pPC)
{
    if (pPC->m_RelationMgr.m_vecRelation.empty())
        BSAssertFail();
    CGObjRelation* pRelation = pPC->m_RelationMgr.GetRelation(0);
    CPublisher* pPublisher = pRelation->m_pPublisher;
    if (pPublisher)
        return pPublisher->m_pOwner;
    return NULL;
}

// sub_516670 (__thiscall player; part 42): the menu entry the player chose in the talk with his
// target NPC. The BYTE goes to the unaligned DWORD +0x201D of the player. With a running menu
// event (+0x2028) the target hears (event, 2, player); otherwise entry 5 and later select the
// entries of the list +0x2194 (the target hears (entry DWORD +4, 0, player)). Without an NPC
// target or for an entry out of range the menu ends.
void CGObjPC::OnTalkMenuSelectReq(CMsg* pMsg)
{
    DWORD dwChoice = pMsg->ReadForwardOnly<BYTE>();
    *(DWORD*)((BYTE*)this + 0x201D) = dwChoice;
    CGObj* pTarget = GetFirstTarget(this);
    if (!pTarget || !pTarget->IsNPCNPC())
    {
        TerminateMenuReq();
        return;
    }
    DWORD dwMenuEvent = m_adw2018[4];
    if (dwMenuEvent)
    {
        pTarget->RaiseEventSingle(dwMenuEvent, 2, (DWORD)this);
        return;
    }
    size_t nCount = m_lst2194.size();
    if (!nCount || dwChoice - 5 > nCount - 1)
    {
        TerminateMenuReq();
        return;
    }
    int nIndex = (int)dwChoice - 5;
    int i = 0;
    for (std::list<PC_LIST2194_ENTRY>::iterator it = m_lst2194.begin();
         it != m_lst2194.end(); ++it, ++i)
    {
        if (i > nIndex)
            return;
        if (i == nIndex)
        {
            pTarget->RaiseEventSingle(it->adw[1], 0, (DWORD)this);
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Part 42

// sub_5167D0 (player in esi, request pushed): the quest of the ID goes to the quest manager of
// the player (sub_571B80; no answer here).
void CGObjPC::OnQuestReq5167D0(CMsg* pMsg)
{
    DWORD dwQuestID;
    *pMsg >> dwQuestID;
    m_QuestManager.Sub571B80(dwQuestID);
}

// sub_516870 (__thiscall player): the bits of the QWORD go into QuestData1 of the player's
// QEVENT_GUIDE quest (stored at once; 0xB0EA {1, the bits}); without the quest {2, 0x5C01}.
void CGObjPC::OnEventGuideReq(CMsg* pMsg)
{
    unsigned __int64 nBits;
    *pMsg >> nBits;
    CMsg* pAck = AllocMsgForPeer(0xB0EA);
    const BYTE* pQuest = GetSingleton_CQuestManager()->FindQuestByName("QEVENT_GUIDE");
    PC_QUEST_DATA_HEAD* pData = NULL;
    if (pQuest)
        pData = (PC_QUEST_DATA_HEAD*)m_QuestManager.FindQuestData(*(const DWORD*)(pQuest + 4));
    BYTE byResult;
    WORD wLen;
    if (pData)
    {
        pData->nQuestData1 |= nBits;
        pData->StoreQuestData();
        byResult = 1;
        pAck->WriteBytes(&byResult, 1);
        wLen = 8;
    }
    else
    {
        *(DWORD*)&nBits = 0x5C01;
        byResult = 2;
        pAck->WriteBytes(&byResult, 1);
        wLen = 2;
    }
    pAck->WriteBytes(&nBits, wLen);
    SendMsgToPeer(pAck);
}

void CGObjPC::OnSkillRestoreReq(CMsg* pMsg)
{
    DWORD dwRefItemID;
    DWORD dwValue;
    BYTE byValue;
    *pMsg >> dwRefItemID;
    *pMsg >> dwValue;
    *pMsg >> byValue;
    const BYTE* pRef = (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(dwRefItemID);
    if (!pRef)
        return;
    int nKind = GetRestoreKind(RefObj_GetCodeName(pRef));
    if (!nKind)
        return;
    WORD wResult = m_SkillBlock.WithdrawSkill(RefObj_GetCodeName(pRef), dwValue, byValue,
                                                   (DWORD)nKind);
    if (wResult != SKILL_RESULT_POSTED)
        SendRestoreError(this, MSG_SKILL_RESTORE_ACK, wResult);
}

void CGObjPC::OnSkillRestore2Req(CMsg* pMsg)
{
    DWORD dwRefItemID;
    DWORD dwValue;
    BYTE byValue;
    *pMsg >> dwRefItemID;
    *pMsg >> dwValue;
    *pMsg >> byValue;
    const BYTE* pRef = (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(dwRefItemID);
    if (!pRef)
        return;
    int nKind = GetRestoreKind(RefObj_GetCodeName(pRef));
    if (!nKind)
        return;
    WORD wResult = m_SkillBlock.WithdrawMastery((DWORD)nKind, RefObj_GetCodeName(pRef),
                                                     dwValue, byValue);
    if (wResult == SKILL_RESULT_POSTED)
        NotifyRelations(NOTIFY_SKILLS);
    else
        SendRestoreError(this, MSG_SKILL_RESTORE2_ACK, wResult);
}

void CGObjPC::OnGuildReqB0FA(CMsg* pMsg)
{
    OnGuildNPCRequest(pMsg, s_ReqB0FA);
}

void CGObjPC::OnGuildReqB0F9(CMsg* pMsg)
{
    if (NotifyIfBlocked(0) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    std::string strName1;
    std::string strName2;
    *pMsg >> strName1 >> strName2;
    std::string strResult;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName1, strResult) == 1)
        return;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName2, strResult) == 1)
        return;
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestNotice(this, &strName1, &strName2);
    if (wResult != 1)
        SendError(MSG_GUILD_B0F9_ACK, wResult);
}

void CGObjPC::OnGuildReqB0FB(CMsg* pMsg)
{
    DWORD dwTargetID;
    *pMsg >> dwTargetID;
    CGObjChar* pTarget = NULL;
    if (FindTarget(dwTargetID, &pTarget, TARGET_FILTER_PLAYER) != 1)
    {
        SendError(MSG_GUILD_B0FB_ACK, GUILD_ERROR_INVALID);
        return;
    }
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        DWORD dwGuildID = GetGuildID();
        if (!GetSingleton_CSiegeFortressMgr()->Sub635470(dwGuildID))
        {
            SendError(MSG_GUILD_B0FB_ACK, GUILD_ERROR_SIEGE_B0FB);
            return;
        }
        // The target is used as a player whatever object the ID found.
        dwGuildID = ((CGObjPC*)pTarget)->GetGuildID();
        if (!GetSingleton_CSiegeFortressMgr()->Sub635470(dwGuildID))
        {
            SendError(MSG_GUILD_B0FB_ACK, GUILD_ERROR_SIEGE_B0FB);
            return;
        }
    }
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::CheckAllianceInvite(this, dwTargetID);
    if (wResult != 1)
        SendError(MSG_GUILD_B0FB_ACK, wResult);
}

void CGObjPC::OnGuildReqB0FD(CMsg* pMsg)
{
    DWORD dwGuildID = pMsg->ReadForwardOnly<DWORD>();
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        DWORD dwOwnGuildID = GetGuildID();
        if (!GetSingleton_CSiegeFortressMgr()->Sub635470(dwOwnGuildID) ||
            !GetSingleton_CSiegeFortressMgr()->Sub635470(dwGuildID))
        {
            SendError(MSG_GUILD_B0FD_ACK, GUILD_ERROR_SIEGE_B0FD);
            return;
        }
    }
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestKickAllianceGuild(this, dwGuildID);
    if (wResult != 1)
        SendError(MSG_GUILD_B0FD_ACK, wResult);
}

void CGObjPC::OnGuildReqB103(CMsg* pMsg)
{
    CGObjChar* pNPC;
    if (!FindGuildNPC(pMsg, &pNPC))
    {
        SendError(MSG_GUILD_B103_ACK, GUILD_ERROR_INVALID);
        return;
    }
    DWORD dwValue;
    *pMsg >> dwValue;
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestB103(this, dwValue);
    if (wResult != 1)
        SendError(MSG_GUILD_B103_ACK, wResult);
}

void CGObjPC::OnGuildReqB104(CMsg* pMsg)
{
    BYTE byCount;
    *pMsg >> byCount;
    GuildValuePairVector vecPair(byCount);
    for (DWORD i = 0; i < byCount; ++i)
    {
        *pMsg >> vecPair[i].first;
        *pMsg >> vecPair[i].second;
    }
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestPermissions(&vecPair, this);
    if (wResult != 1)
        SendError(MSG_GUILD_B104_ACK, wResult);
}

void CGObjPC::OnGuildReqB105(CMsg* pMsg)
{
    OnGuildNPCRequest(pMsg, s_ReqB105);
}

void CGObjPC::OnGuildVoteReq(CMsg* pMsg)
{
    CGObjChar* pNPC;
    if (!FindGuildNPC(pMsg, &pNPC))
    {
        SendRefused(this, pMsg, MSG_GUILD_VOTE_ACK, GUILD_ERROR_INVALID);
        return;
    }
    DWORD dwValue;
    BYTE byValue;
    *pMsg >> dwValue;
    *pMsg >> byValue;
    CVoteManager* pVoteMgr = GetSingleton_CVoteManager();
    WORD wResult = pVoteMgr->Vote(dwValue, CharID(), byValue);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_GUILD_VOTE_ACK, wResult);
}

void CGObjPC::OnGuildReqB250(CMsg* pMsg)
{
    OnGuildNPCRequest(pMsg, s_ReqB250);
}

void CGObjPC::OnGuildReqB251(CMsg* pMsg)
{
    OnGuildNPCRequest(pMsg, s_ReqB251);
}

void CGObjPC::OnGuildStorageReq(CMsg* pMsg)
{
    CGObjChar* pNPC;
    WORD wResult;
    if (!FindGuildNPC(pMsg, &pNPC))
    {
        wResult = GUILD_ERROR_INVALID;
    }
    else if (!m_pGuildMember)
    {
        wResult = GUILD_ERROR_NO_GUILD;
    }
    else if (CGuild::GetLevelChecked(Guild()) < 2)
    {
        wResult = GUILD_ERROR_GUILD_LEVEL;
    }
    else
    {
        // Only the member that holds the guild lock opens the storage.
        GuildMember* pLock = Guild()->m_pLockMember;
        if (!pLock || (__int64)pLock->GetCharID() != GetID64())
        {
            wResult = GUILD_ERROR_NOT_LOCKER;
        }
        else
        {
            wResult = ((CGObjNPCNPC*)pNPC)->OnAvatarStorageRequest(this);
            if (wResult == 1)
                return;
        }
    }
    SendRefused(this, pMsg, MSG_GUILD_STORAGE_ACK, wResult);
}

void CGObjPC::OnGuildReqB256(CMsg* pMsg)
{
    if (!m_pGuildMember)
    {
        SendRefused(this, pMsg, MSG_GUILD_B256_ACK, GUILD_ERROR_NO_GUILD);
        return;
    }
    DWORD dwValue;
    std::string strText;
    *pMsg >> dwValue;
    *pMsg >> strText;
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestB256(&strText, this, dwValue);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_GUILD_B256_ACK, wResult);
}

void CGObjPC::OnGuildReqB258(CMsg* pMsg)
{
    DWORD dwValue = pMsg->ReadForwardOnly<DWORD>();
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestB258(dwValue, this);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_GUILD_B258_ACK, wResult);
}

void CGObjPC::OnGuildReqB259(CMsg* pMsg)
{
    CGObjChar* pNPC;
    if (!FindGuildNPC(pMsg, &pNPC))
    {
        SendRefused(this, pMsg, MSG_GUILD_B259_ACK, GUILD_ERROR_INVALID);
        return;
    }
    BYTE byValue = pMsg->ReadForwardOnly<BYTE>();
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestB259(byValue, this);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_GUILD_B259_ACK, wResult);
}

void CGObjPC::OnGuildReqB0FF(CMsg* pMsg)
{
    DWORD dwValue = pMsg->ReadForwardOnly<DWORD>();
    BYTE byValue = pMsg->ReadForwardOnly<BYTE>();
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestB0FF(byValue, this, dwValue);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_GUILD_B0FF_ACK, wResult);
}

void CGObjPC::OnGuildInfoReq(CMsg* pMsg)
{
    CGObjChar* pNPC;
    if (!FindGuildNPC(pMsg, &pNPC))
    {
        SendError(MSG_GUILD_INFO_ACK, GUILD_ERROR_INVALID);
        return;
    }
    CGuildCommon* pGuild = Guild();
    if (!pGuild)
    {
        SendError(MSG_GUILD_INFO_ACK, GUILD_ERROR_NO_GUILD);
        return;
    }
    CMsg* pAck = AllocMsgForPeer(MSG_GUILD_INFO_ACK);
    if (!pAck)
    {
        BSAssertFail();
        return;
    }
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    pGuild->WriteGPHistoryList(pAck);
    SendMsgToPeer(pAck);
}

void CGObjPC::OnMessengerReqB302(CMsg* pMsg)
{
    std::string strName;
    *pMsg >> strName;
    GetSingleton_CMessengerMgr();
    WORD wResult = CMessenger::RequestAddFriend(this, strName);
    if (wResult != 1)
        SendError(MSG_MESSENGER_B302_ACK, wResult);
}

void CGObjPC::OnMessengerReqB304(CMsg* pMsg)
{
    DWORD dwValue = pMsg->ReadForwardOnly<DWORD>();
    GetSingleton_CMessengerMgr();
    WORD wResult = CMessengerMgr::RequestRemoveFriend(this, dwValue);
    if (wResult != 1)
        SendError(MSG_MESSENGER_B304_ACK, wResult);
}

void CGObjPC::OnMessengerReqB309(CMsg* pMsg)
{
    if (NotifyIfBlocked(0) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    std::string strName1;
    std::string strName2;
    *pMsg >> strName1 >> strName2;
    std::string strResult;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName1, strResult) == 1)
    {
        SendError(MSG_MESSENGER_B309_ACK, 2);
        return;
    }
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName2, strResult) == 1)
    {
        SendError(MSG_MESSENGER_B309_ACK, MESSENGER_ERROR_NAME);
        return;
    }
    GetSingleton_CMessengerMgr();
    WORD wResult = CMessengerMgr::RequestSendMemo(this, &strName1, &strName2);
    if (wResult != 1)
        SendError(MSG_MESSENGER_B309_ACK, wResult);
}

void CGObjPC::OnGuildMailReq(CMsg* pMsg)
{
    if (NotifyIfBlocked(0) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    CGuildCommon* pGuild = (CGuildCommon*)m_pGuildMember;
    if (!pGuild)
    {
        SendRefused(this, pMsg, MSG_MESSENGER_MAIL_ACK, MESSENGER_ERROR_NO_GUILD);
        return;
    }
    BYTE byKind;
    *pMsg >> byKind;
    if (byKind == GUILD_MAIL_MEMBERS)
    {
        if (CGuild::GetLevelChecked(pGuild) < 3)
        {
            SendRefused(this, pMsg, MSG_MESSENGER_MAIL_ACK, MESSENGER_ERROR_LEVEL);
            return;
        }
    }
    else if (byKind == GUILD_MAIL_ANY)
    {
        if (CGuild::GetLevelChecked(pGuild) < 4)
        {
            SendRefused(this, pMsg, MSG_MESSENGER_MAIL_ACK, MESSENGER_ERROR_LEVEL);
            return;
        }
    }
    else
    {
        SendRefused(this, pMsg, MSG_MESSENGER_MAIL_ACK, 5);
        return;
    }
    BYTE byCount;
    *pMsg >> byCount;
    std::string strResult;
    std::string strName;
    std::vector<std::string> vecName;
    vecName.reserve(byCount);
    for (int i = 0; i < byCount; ++i)
    {
        *pMsg >> strName;
        if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strResult) == 1)
        {
            pMsg->SkipRemaining();
            return;
        }
        if (byKind != GUILD_MAIL_MEMBERS || CGuild::FindMemberByName(strName.c_str(), pGuild))
            vecName.push_back(strName);
    }
    std::string strText;
    *pMsg >> strText;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strText, strResult) == 1)
        return;
    GetSingleton_CMessengerMgr();
    WORD wResult = CMessengerMgr::SendGuildMail(&vecName, this, &strText);
    if (wResult != 1)
        SendError(MSG_MESSENGER_MAIL_ACK, wResult);
}

void CGObjPC::OnMessengerReqB308(CMsg* pMsg)
{
    BYTE byValue = pMsg->ReadForwardOnly<BYTE>();
    GetSingleton_CMessengerMgr();
    WORD wResult = CMessengerMgr::ReadMemo(this, byValue);
    if (wResult != 1)
        SendError(MSG_MESSENGER_B308_ACK, wResult);
}

void CGObjPC::OnMessengerReqB30A(CMsg* pMsg)
{
    BYTE byValue = pMsg->ReadForwardOnly<BYTE>();
    GetSingleton_CMessengerMgr();
    WORD wResult = CMessengerMgr::DeleteMemo(this, byValue);
    if (wResult != 1)
        SendError(MSG_MESSENGER_B30A_ACK, wResult);
}

void CGObjPC::OnGuildWarReq(CMsg* pMsg)
{
    std::string strGuildName;
    *pMsg >> strGuildName;
    GUILD_WAR_REQUEST request;
    request.b00 = 0;
    request.bVictoryPointIndex = 0;
    request.dwDuration = 0;
    request.dwLodgedGold = 0;
    GuildWarRequest_ReadFromMsg(request, pMsg);
    GetSingleton_CGuildManager();
    WORD wResult = CGuildManager::RequestWar(&strGuildName, this, &request);
    if (wResult != 1)
        SendError(MSG_GUILD_WAR_ACK, wResult);
}

void CGObjPC::OnGuildReqB114(CMsg* pMsg)
{
    OnGuildNPCRequest(pMsg, s_ReqB114);
}

void CGObjPC::OnGuildReqB113(CMsg* pMsg)
{
    OnGuildNPCRequest(pMsg, s_ReqB113);
}

// ---------------------------------------------------------------------------------------------
// The auto invest setting (part 43)

void CGObjPC::SetAutoInvest(BYTE byAutoInvest)
{
    CInstancePC* pRecord = PCRecord(this);
    if ((byAutoInvest & 1) && pRecord->MaxLevel > 0x13)
        return;
    if (pRecord->AutoInvestExp == byAutoInvest)
        return;
    pRecord->SetColumn(&InstancePCData::AutoInvestExp, byAutoInvest);
    CMsg* pMsg = GameMsg_Alloc(0xB402);
    DWORD dwGameID = m_dwGameID;
    pMsg->WriteBytes(&dwGameID, 4);
    pMsg->WriteBytes(&byAutoInvest, 1);
    SendToRegion(this, pMsg);
}

void CGObjPC::OnAutoInvestReq(CMsg* pMsg)
{
    BYTE byAutoInvest = pMsg->ReadForwardOnly<BYTE>();
    SetAutoInvest(byAutoInvest);
}

// ---------------------------------------------------------------------------------------------
// Part 43: the client configuration and the 0x711B relay

void CGObjPC::OnClientConfigRequest(CMsg* pMsg)
{
    BYTE byKind = 0;
    *pMsg >> byKind;
    switch (byKind)
    {
    case 0:
        m_ClientConfig.Reset(pMsg);
        return;
    case 1:
        m_ClientConfig.OnSetQuickSlot(pMsg);
        return;
    case 2:
        m_ClientConfig.OnSetOptions(pMsg);
        return;
    }
    LogPrintf(0x2000001, "Unhandled Client Config Data Msg Type was Detected!!! (%d)", byKind);
    BSAssertFail();
}

void CGObjPC::RelayRequest711B(CMsg* pMsg)
{
    BYTE abyValue[2] = { 0, 0 };
    *pMsg >> abyValue[0];
    *pMsg >> abyValue[1];
    CMsg* pRelay = g_pBSNet->AllocMsg(FALSE);
    pRelay->SetOpcode(0x711B);
    DWORD dwJID = GetJID();
    DWORD dwGameID = m_dwGameID;
    pRelay->WriteBytes(&dwJID, 4);
    pRelay->WriteBytes(&dwGameID, 4);
    pRelay->WriteBytes(&abyValue[0], 1);
    pRelay->WriteBytes(&abyValue[1], 1);
    CMainProcess::SendToShardManager(pRelay);
}

// ---------------------------------------------------------------------------------------------
// The whisper block list (part 43)

void CGObjPC::OnWhisperBlockReq(CMsg* pMsg)
{
    BYTE byKind = 0;
    BYTE byResult = 4;
    GetID64();
    std::string strName;
    WMGR::CWhisperManager* pMgr = &m_WhisperMgr;
    if (!pMgr)
        BSAssertFail();
    *pMsg >> byKind;
    *pMsg >> strName;
    if (byKind == 1)
    {
        switch (pMgr->AddBlock(strName))
        {
        case 0:
            return;
        case 1:
            byResult = 3;
            break;
        case 2:
            byResult = 1;
            break;
        case 3:
            byResult = 2;
            break;
        default:
            byResult = 4;
            break;
        }
    }
    else if (byKind == 2)
    {
        int nResult = pMgr->DelBlock(strName);
        if (nResult == 0)
            return;
        byResult = (BYTE)(2 * (nResult != 3) + 2);
    }
    else
    {
        BSAssertFail();
    }
    CMsg* pAck = AllocMsgForPeer(0xB30D);
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    SendMsgToPeer(pAck);
}

void CGObjPC::OnCampCreateReq(CMsg* pMsg)
{
    DWORD dwValue = 0;
    WORD wResult = CheckCreateCamp(&dwValue);
    if (wResult != 1)
    {
        pMsg->SkipRemaining();
        if (wResult == CAMP_ERROR_CREATE_WAIT)
            SendRefusedWithValue(this, MSG_CAMP_CREATE_ACK, wResult, dwValue);
        else
            SendError(MSG_CAMP_CREATE_ACK, wResult);
        return;
    }
    if (!FindCampNPC(pMsg))
    {
        SendError(MSG_CAMP_CREATE_ACK, CAMP_ERROR_INVALID);
        return;
    }
    AssertCampManager();
    wResult = CTrainingCampManager::RequestCreate(this);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_CAMP_CREATE_ACK, wResult);
}

void CGObjPC::OnCampReqB471(CMsg* pMsg)
{
    DWORD dwValue = 0;
    WORD wResult = CheckCampLeaderRequest(&dwValue);
    if (wResult == CAMP_ERROR_B471_WAIT)
    {
        pMsg->SkipRemaining();
        SendRefusedWithValue(this, MSG_CAMP_B471_ACK, wResult, dwValue);
        return;
    }
    if (wResult != 1)
    {
        // BUG(GS-850): the refusal of the check is answered with the create opcode 0xB470.
        SendRefused(this, pMsg, MSG_CAMP_CREATE_ACK, wResult);
        return;
    }
    AssertCampManager();
    wResult = CTrainingCampManager::RequestB471(this);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_CAMP_B471_ACK, wResult);
}

void CGObjPC::OnCampInviteReq(CMsg* pMsg)
{
    DWORD dwGameID;
    *pMsg >> dwGameID;
    WORD wResult = CheckCampInvite(dwGameID);
    if (wResult != 1)
    {
        SendError(MSG_CAMP_INVITE_ACK, wResult);
        return;
    }
    CGObjChar* pTarget = NULL;
    wResult = FindTarget(dwGameID, &pTarget, TARGET_FILTER_PLAYER);
    if (wResult != 1)
    {
        SendError(MSG_CAMP_INVITE_ACK, wResult);
        return;
    }
    if (!pTarget->IsPC())
    {
        SendError(MSG_CAMP_INVITE_ACK, CAMP_ERROR_INVALID);
        return;
    }
    if (pTarget->GetLevel() > CAMP_TRAINEE_MAX_LEVEL)
    {
        if (pTarget->GetLevel() > CAMP_MENTOR_MAX_LEVEL)
        {
            SendError(MSG_CAMP_INVITE_ACK, CAMP_ERROR_INVALID);
            return;
        }
        if (m_pTrainingCamp->IsMentorFull())
        {
            SendError(MSG_CAMP_INVITE_ACK, CAMP_ERROR_MENTOR_FULL);
            return;
        }
    }
    else if (m_pTrainingCamp->IsTraineeFull())
    {
        SendError(MSG_CAMP_INVITE_ACK, CAMP_ERROR_TRAINEE_FULL);
        return;
    }
    CGObjPC* pTargetPC = (CGObjPC*)pTarget;
    wResult = pTargetPC->CheckCampJoin(this);
    if (wResult != 1)
    {
        SendError(MSG_CAMP_INVITE_ACK, wResult);
        return;
    }
    GetSingleton_CTrainingCampManager();
    wResult = CTrainingCampManager::Invite(pTargetPC, this, m_pTrainingCamp);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_CAMP_INVITE_ACK, wResult);
}

void CGObjPC::OnCampKickReq(CMsg* pMsg)
{
    CTrainingCampCommon* pCamp = m_pTrainingCamp;
    if (!pCamp)
    {
        SendRefused(this, pMsg, MSG_CAMP_KICK_ACK, CAMP_ERROR_NO_CAMP);
        return;
    }
    if (!pCamp->IsMemberLeader(CharID()))
    {
        SendRefused(this, pMsg, MSG_CAMP_KICK_ACK, CAMP_ERROR_NOT_LEADER);
        return;
    }
    std::string strName;
    *pMsg >> strName;
    TrainingCampMember* pMember =
        CTrainingCamp::FindMemberByName(m_pTrainingCamp, strName.c_str());
    if (!pMember)
    {
        SendError(MSG_CAMP_KICK_ACK, CAMP_ERROR_NO_MEMBER);
        return;
    }
    DWORD dwCharID = CharID();
    if (pMember->GetCharID() == dwCharID)
    {
        SendError(MSG_CAMP_KICK_ACK, CAMP_ERROR_NOT_LEADER);
        return;
    }
    if (!pMember->IsPastFirstDay())
    {
        SendError(MSG_CAMP_KICK_ACK, CAMP_ERROR_KICK);
        return;
    }
    GetSingleton_CTrainingCampManager();
    WORD wResult = CTrainingCampManager::RequestRemoveMember(this, pMember, 2);
    if (wResult != 1)
        SendError(MSG_CAMP_KICK_ACK, wResult);
}

void CGObjPC::OnCampLeaveReq(CMsg* pMsg)
{
    if (!m_pTrainingCamp)
    {
        SendRefused(this, pMsg, MSG_CAMP_LEAVE_ACK, CAMP_ERROR_NO_CAMP);
        return;
    }
    DWORD dwCharID = CharID();
    if (m_pTrainingCamp->IsMemberLeader(dwCharID) == 1)
    {
        SendError(MSG_CAMP_LEAVE_ACK, CAMP_ERROR_NOT_LEADER);
        return;
    }
    TrainingCampMember* pMember = m_pTrainingCamp->FindMember(dwCharID);
    if (!pMember)
    {
        SendRefused(this, pMsg, MSG_CAMP_LEAVE_ACK, CAMP_ERROR_NO_MEMBER);
        return;
    }
    if (!pMember->IsPastFirstDay())
    {
        // BUG(GS-851): this refusal is answered with the kick opcode 0xB473.
        SendError(MSG_CAMP_KICK_ACK, CAMP_ERROR_LEAVE);
        return;
    }
    GetSingleton_CTrainingCampManager();
    WORD wResult = CTrainingCampManager::RequestRemoveMember(this, pMember, 1);
    if (wResult != 1)
        SendError(MSG_CAMP_LEAVE_ACK, wResult);
}

void CGObjPC::OnCampGraduateReq(CMsg* pMsg)
{
    if (!m_pTrainingCamp)
    {
        SendRefused(this, pMsg, MSG_CAMP_GRADUATE_ACK, CAMP_ERROR_NO_CAMP);
        return;
    }
    DWORD dwCharID = CharID();
    if (m_pTrainingCamp->IsMemberLeader(dwCharID) == 1)
    {
        SendRefused(this, pMsg, MSG_CAMP_GRADUATE_ACK, CAMP_ERROR_STATE);
        return;
    }
    TrainingCampMember* pMember = m_pTrainingCamp->FindMember(dwCharID);
    if (!pMember)
    {
        SendRefused(this, pMsg, MSG_CAMP_GRADUATE_ACK, CAMP_ERROR_NO_MEMBER);
        return;
    }
    BOOL bCheckLevel = TRUE;
    BOOL bTooLow = FALSE;
    if (pMember->IsTrainee())
        bTooLow = GetMaxLevel() < CAMP_TRAINEE_MAX_LEVEL + 1;
    else if (pMember->IsMentor())
        bTooLow = GetMaxLevel() < CAMP_MENTOR_MAX_LEVEL + 1;
    else
        bCheckLevel = FALSE;
    if (bCheckLevel && bTooLow)
    {
        SendRefused(this, pMsg, MSG_CAMP_GRADUATE_ACK, CAMP_ERROR_LEVEL);
        return;
    }
    BYTE byRating = pMsg->ReadForwardOnly<BYTE>();
    int nValue = 0;
    if (pMember->IsTrainee())
    {
        if (byRating >= 5)
        {
            SendError(MSG_CAMP_GRADUATE_ACK, CAMP_ERROR_STATE);
            return;
        }
        nValue = s_anTraineeRating[byRating];
    }
    GetSingleton_CTrainingCampManager();
    WORD wResult = CTrainingCampManager::RequestGraduate(this, pMember, 1, nValue);
    if (wResult != 1)
        SendError(MSG_CAMP_GRADUATE_ACK, wResult);
}

void CGObjPC::OnCampGraduateMemberReq(CMsg* pMsg)
{
    CTrainingCampCommon* pCamp = m_pTrainingCamp;
    if (!pCamp)
    {
        SendRefused(this, pMsg, MSG_CAMP_GRADUATE2_ACK, CAMP_ERROR_NO_CAMP);
        return;
    }
    if (!pCamp->IsMemberLeader(CharID()))
    {
        SendRefused(this, pMsg, MSG_CAMP_GRADUATE2_ACK, CAMP_ERROR_NOT_LEADER);
        return;
    }
    std::string strName;
    *pMsg >> strName;
    TrainingCampMember* pMember =
        CTrainingCamp::FindMemberByName(m_pTrainingCamp, strName.c_str());
    if (!pMember)
    {
        SendError(MSG_CAMP_GRADUATE2_ACK, CAMP_ERROR_NO_MEMBER);
        return;
    }
    DWORD dwCharID = CharID();
    if (pMember->GetCharID() == dwCharID)
    {
        SendError(MSG_CAMP_GRADUATE2_ACK, CAMP_ERROR_STATE);
        return;
    }
    // The record is read before the class tests (which allow a member without record).
    BYTE byMaxLevel = pMember->m_pRecord->CharMaxLevel;
    if ((pMember->IsTrainee() && byMaxLevel <= CAMP_TRAINEE_MAX_LEVEL + 1) ||
        (pMember->IsMentor() && byMaxLevel <= CAMP_MENTOR_MAX_LEVEL + 1))
    {
        SendError(MSG_CAMP_GRADUATE2_ACK, CAMP_ERROR_GRADUATE);
        return;
    }
    GetSingleton_CTrainingCampManager();
    WORD wResult = CTrainingCampManager::RequestGraduate(this, pMember, 0, 1);
    if (wResult != 1)
        SendError(MSG_CAMP_GRADUATE2_ACK, wResult);
}

void CGObjPC::OnCampReqB477(CMsg* pMsg)
{
    if (NotifyIfBlocked(0) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    if (!m_pTrainingCamp)
    {
        SendRefused(this, pMsg, MSG_CAMP_B477_ACK, CAMP_ERROR_NO_CAMP);
        return;
    }
    if (!m_pTrainingCamp->IsMemberLeader(CharID()))
    {
        SendRefused(this, pMsg, MSG_CAMP_B477_ACK, CAMP_ERROR_NOT_LEADER);
        return;
    }
    std::string strFirst;
    std::string strSecond;
    *pMsg >> strFirst;
    *pMsg >> strSecond;
    std::string strResult;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strFirst, strResult) == 1)
        return;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strSecond, strResult) == 1)
        return;
    GetSingleton_CTrainingCampManager();
    WORD wResult = CTrainingCampManager::RequestNotice(this, &strSecond, &strFirst);
    if (wResult != 1)
        SendError(MSG_CAMP_B477_ACK, wResult);
}

void CGObjPC::OnCampReqB478(CMsg* pMsg)
{
    if (!FindCampNPC(pMsg))
    {
        SendError(MSG_CAMP_B478_ACK, CAMP_ERROR_INVALID);
        return;
    }
    AssertCampManager();
    WORD wResult = g_pTrainingCampManager->SendRecruitBoard(this);
    if (wResult != 1)
        SendError(MSG_CAMP_B478_ACK, wResult);
}

void CGObjPC::OnCampReqB47D(CMsg* pMsg)
{
    AssertCampManager();
    WORD wResult = CTrainingCampManager::AnswerApplication(this, pMsg);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_CAMP_B47D_ACK, wResult);
}

void CGObjPC::OnCampReqB47E(CMsg* pMsg)
{
    AssertCampManager();
    WORD wResult = CTrainingCampManager::Apply(this, pMsg);
    if (wResult != 1)
        SendRefused(this, pMsg, MSG_CAMP_B47E_ACK, wResult);
}

void CGObjPC::OnCampBuffNoticeReq(CMsg* /*pMsg*/)
{
    CTrainingCampCommon* pCamp = m_pTrainingCamp;
    if (!pCamp)
        return;
    TrainingCampMember* pMember = pCamp->FindMember(CharID());
    if (!pMember || pMember->IsLeader() == 1)
        return;
    TrainingCampMemberBuffData* pBuff = pMember->GetSaveUpBuff();
    if (!pBuff || !pBuff->m_pRecord)
        return;
    TIMESTAMP_STRUCT start = pBuff->m_pRecord->StartingTime;
    if ((DWORD)Timestamp_GetSpanToNow(2, &start) < 60)
        return;
    CInstanceTrainingCampMember* pLeader = m_pTrainingCamp->m_pLeader;
    if (!pLeader)
        return;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x7C84);
    const int* pnPoints = &pBuff->m_pRecord->RemainBuffPoint;
    const char* pszLeader = pLeader->CharName.c_str();
    *pMsg << GetCharName();
    *pMsg << pszLeader;
    pMsg->WriteBytes(pnPoints, 4);
    CMainProcess::SendToShardManager(pMsg);
}

void CGObjPC::OnSiegeNPCReq(CMsg* pMsg)
{
    DWORD dwGameID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
    CGObjChar* pNPC = NULL;
    WORD wResult;
    if (byKind != SIEGE_KIND_BY_ID_A && byKind != SIEGE_KIND_BY_ID_B)
    {
        CGObjChar* pFound = NULL;
        wResult = FindInteractionNPC(&pFound, dwGameID);
        if (wResult != 1)
            goto refused;
        pNPC = pFound;
    }
    if (byKind >= SIEGE_KIND_COUNT)
    {
        wResult = SIEGE_ERROR_KIND;
        goto refused;
    }
    if (byKind == SIEGE_KIND_BY_ID_A)
    {
        GetSingleton_CSiegeFortressMgr()->Sub633EC0(this, pMsg, dwGameID);
        return;
    }
    if (byKind == SIEGE_KIND_BY_ID_B)
    {
        GetSingleton_CSiegeFortressMgr()->Sub634020(this, pMsg, dwGameID);
        return;
    }
    {
        const SIEGE_NPC_CASE& entry = s_aSiegeCase[byKind];
        if (!pNPC->HasInteraction(entry.byInteraction))
        {
            wResult = SIEGE_ERROR_INTERACTION;
            goto refused;
        }
        CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
        if (byKind == SIEGE_KIND_CHECK_ONLY)
            return;
        (pMgr->*entry.pfnJob)(this, pMsg, pNPC);
        return;
    }

refused:
    pMsg->SkipRemaining();
    {
        CMsg* pAck = AllocMsgForPeer(MSG_SIEGE_NPC_ACK);
        BYTE byFailed = 2;
        pAck->WriteBytes(&byKind, 1);
        pAck->WriteBytes(&byFailed, 1);
        pAck->WriteBytes(&wResult, 2);
        SendMsgToPeer(pAck);
    }
}

int CGObjPC::RunSiegeGMJob(CMsg* pMsg, BYTE byKind)
{
    switch (byKind)
    {
    case 10:
        return AssertedSiegeMgr()->Sub6341B0(this, pMsg, NULL);
    case 11:
        return AssertedSiegeMgr()->Sub634350(this, pMsg, NULL);
    case 12:
        return AssertedSiegeMgr()->Sub634950(this, pMsg, NULL);
    case 21:
        return AssertedSiegeMgr()->Sub634E30(this, pMsg, this);
    default:
        return 0;
    }
}

void CGObjPC::OnFortressTeleportReq(CMsg* pMsg)
{
    WORD wResult = 1;
    DWORD dwID = pMsg->ReadForwardOnly<DWORD>();
    WORD wWorld = 0;
    WORD wRegion = 0;
    Vector3 vPos;
    const BYTE* pStruct;
    if (!AssertedSiegeMgr()->Sub635370(dwID, &wResult, this))
        goto refused;
    {
        WORD wFortressID = (WORD)AssertedSiegeMgr()->Sub6353A0(dwID);
        if (!wFortressID)
        {
            wResult = FORTRESS_ERROR_FORTRESS;
            goto refused;
        }
        if (!g_pGameReferenceData)
            BSAssertFail();
        pStruct = g_pGameReferenceData->PickFortressStruct(wFortressID, 2, 0);
        if (!pStruct)
        {
            wResult = FORTRESS_ERROR_STRUCT;
            goto refused;
        }
    }
    {
        if (!g_pGameWorldMgr)
            BSAssertFail();
        CGameWorldMgr* pWorldMgr = g_pGameWorldMgr;
        GOBJ_POSITION pos;
        if (pWorldMgr->Sub5F6C90(*(const DWORD*)GetWorldID(&pos)))
        {
            wResult = FORTRESS_ERROR_WORLD;
            goto refused;
        }
    }
    if (HasTimedJob(TIMED_JOB_PENALTY, TIMED_JOB_FORTRESS_TELEPORT))
    {
        wResult = FORTRESS_ERROR_TIMED_JOB;
        goto refused;
    }
    if (!RegisterTimedJob(TIMED_JOB_PENALTY, TIMED_JOB_FORTRESS_TELEPORT,
                                 FORTRESS_TELEPORT_TIME, 0, 0, 0, 0, 0, 0, 0))
        BSAssertFail();
    {
        DWORD dwRegion = 0;
        WORD wPointWorld = 0;
        ((const AJ_POINT_RECORD*)pStruct)->Get48(&vPos, &wRegion, &wPointWorld);
        dwRegion = wRegion;
        wWorld = wPointWorld;
        DWORD dwWorldRegion = MAKELONG(wWorld, 1);
        MoveTo(&dwWorldRegion, (WORD)dwRegion, vPos.x, vPos.y, vPos.z, 2);
    }
    return;

refused:
    pMsg->SkipRemaining();
    {
        CMsg* pAck = AllocMsgForPeer(MSG_FORTRESS_TELEPORT_ACK);
        BYTE byFailed = 2;
        pAck->WriteBytes(&byFailed, 1);
        pAck->WriteBytes(&wResult, 2);
        SendMsgToPeer(pAck);
    }
}

// ---------------------------------------------------------------------------------------------
// Part 43: the battle arena, service entry and item quotation requests

void CGObjPC::OnBattleArenaReq(CMsg* pMsg)
{
    BYTE byValue;
    *pMsg >> byValue;
    if (!g_pBattleArenaManager)
        BSAssertFail();
    CBattleArenaManager* pMgr = g_pBattleArenaManager;
    pMgr->OnPlayerRequest(GetJID(), byValue, pMsg);
}

void CGObjPC::OnServiceEntryReq(CMsg* pMsg)
{
    BYTE byKind;
    BYTE byValue;
    *pMsg >> byKind;
    *pMsg >> byValue;
    CTimedJob* pEntry = m_TimedJobMgr.FindByCategory(byKind);
    if (pEntry)
        ((CTJ_PremiumKeeper*)pEntry)->OnServiceEntryReq(byValue);   // sub_653560
}

void CGObjPC::OnItemQuotationReq(CMsg* pMsg)
{
    DWORD dwNpcID = 0;
    *pMsg >> dwNpcID;
    AQ_ItemQuotation* pJob = AQ_ItemQuotation::Alloc();
    if (!pJob->Init(dwNpcID, GetJID()))
    {
        // Init always succeeds; the job would still be posted after its return to the pool.
        LogPrintf(0x1000000, "Failed to initialize ItemQuotation Data");
        pJob->ReturnToPool();
    }
    if (!GameDBJob_Post(pJob, 0))
        LogPrintf(0x1000000, "Failed to initialize ItemQuotation Data");
}

// sub_51A960 (__stdcall player, mask; sub_4C8D10, sub_4F0C90, sub_5237B0, sub_526090,
// sub_60E800, CGObjPC::vf391): only for a trader (type 1). The mask 0x40 / 0x41 ends the safe
// trade, 0x50 starts it (with the values and TRADE_SAFETY_NUM of the reference data), 0x51
// tells it; another mask ends it and asserts.
void CGObjPC::SendTrijobState(DWORD dwMask)
{
    CGObjChar* pChar = this;
    CGObjPC* pPC = (CGObjPC*)pChar;
    BYTE byMask = (BYTE)dwMask;
    PC_TRIJOB_BLOCK* pBlock = &pPC->m_Trijob;
    if (!pBlock || pBlock->GetJobType() != 1)
        return;
    BYTE bySafetyNum = 0;
    int nSafetyNum = 0;
    if (!g_pGameReferenceData)
        BSAssertFail();
    if (GameReferenceData_GetConfigInt("TRADE_SAFETY_NUM", &nSafetyNum))
        bySafetyNum = (BYTE)nSafetyNum;
    else
        BSAssertFail();
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_TRIJOB_STATE);
    BYTE byState;
    BYTE byValue;
    BYTE byEnd = 0x40;
    switch (byMask)
    {
    case 0x40:
    case 0x41:
        pBlock->SetSafeTradeStatus(0);
        byState = pBlock->GetSafeTradeStatus();
        pMsg->WriteBytes(&byState, 1);
        pMsg->WriteBytes(&byMask, 1);
        break;
    case 0x50:
        pBlock->SetSafeTradeStatus(1);
        byValue = (BYTE)pBlock->GetSafeTradeAbleCount();
        byState = pBlock->GetSafeTradeStatus();
        pMsg->WriteBytes(&byState, 1);
        pMsg->WriteBytes(&byMask, 1);
        pMsg->WriteBytes(&byValue, 1);
        pMsg->WriteBytes(&bySafetyNum, 1);
        break;
    case 0x51:
        if (pBlock->GetSafeTradeStatus())
        {
            byValue = (BYTE)pBlock->GetSafeTradeAbleCount();
            byState = pBlock->GetSafeTradeStatus();
            pMsg->WriteBytes(&byState, 1);
            pMsg->WriteBytes(&byMask, 1);
            pMsg->WriteBytes(&byValue, 1);
            pMsg->WriteBytes(&bySafetyNum, 1);
        }
        else
        {
            byState = pBlock->GetSafeTradeStatus();
            pMsg->WriteBytes(&byState, 1);
            pMsg->WriteBytes(&byEnd, 1);
        }
        break;
    default:
        pBlock->SetSafeTradeStatus(0);
        byState = pBlock->GetSafeTradeStatus();
        pMsg->WriteBytes(&byState, 1);
        pMsg->WriteBytes(&byEnd, 1);
        BSAssertFail();
        break;
    }
    pPC->SendMsgToPeer(pMsg);
}

// 203 (0x51ABB0): not on a teenage shard; from MaxLevel 105 the player gets 0x34E1 with 1 in a
// temple world (INS_TEMPLE_*) or when sub_572340 of his quests says so, else 0. A world without
// reference asserts and sends nothing.
void CGObjPC::NotifyClientAPIconStatus()
{
    if (!g_pMainProcess)
        BSAssertFail();
    if (g_pMainProcess->m_ShardInfo.bTeenage == 1)
        return;
    BYTE byStatus = 0;
    if (GetMaxLevel() < ASSOCIATION_MIN_LEVEL)
        return;
    if (!g_pGameReferenceData)
        BSAssertFail();
    CReferenceData* pRef = g_pGameReferenceData;
    GOBJ_POSITION pos;
    const BYTE* pWorld = pRef->FindWorldRef(GetWorldID(&pos)->wGameWorldID);
    if (!pWorld)
    {
        BSAssertFail();
        return;
    }
    const std::string& strName = *(const std::string*)(pWorld + 8);
    int nTempleLen = lstrlenA("INS_TEMPLE_SELK");
    int nNameLen = lstrlenA(strName.c_str());
    BOOL bTemple = CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, strName.c_str(),
                                  nNameLen, "INS_TEMPLE_SELK", nTempleLen) == CSTR_EQUAL;
    const int nTemples = sizeof(s_apszTempleWorld) / sizeof(s_apszTempleWorld[0]);
    for (int i = 0; !bTemple && i < nTemples; ++i)
        bTemple = Util_StrCmpNoCase(strName.c_str(), s_apszTempleWorld[i]) == 0;
    if (bTemple)
        byStatus = 1;
    if (m_QuestManager.Sub572340() == 1)
        byStatus = 1;
    CMsg* pMsg = AllocMsgForPeer(MSG_AP_ICON_STATUS);
    pMsg->WriteBytes(&byStatus, 1);
    SendMsgToPeer(pMsg);
}

// sub_51AD80 (__thiscall player, request pushed): {kind; kind 0: the NPC ID}: the reputation of
// the two associations (0xB4DF {0, the two blocks}); kind 0 needs an association NPC of another
// side than the player's job (a hunter at the merchant / hunter NPC, a trader or thief at the
// thief NPC: {1, 1}). {1, error}: 3 no job, 4 below MaxLevel 105, 2 no such NPC, 0 a failure.
void CGObjPC::OnAssociationInfoReq(CMsg* pMsg)
{
    ASSOCIATION_REPUTATION repFirst;
    ASSOCIATION_REPUTATION repSecond;
    memset(&repFirst, 0, sizeof(repFirst));
    memset(&repSecond, 0, sizeof(repSecond));
    BYTE byKind = 0xFF;
    CGObjChar* pNPC = NULL;
    CMsg* pAck = AllocMsgForPeer(MSG_ASSOCIATION_INFO_ACK);
    PC_TRIJOB_BLOCK* pBlock = &m_Trijob;
    if (!pBlock)
    {
        SendAssociationFailure(this, pAck, 0);
        return;
    }
    if (!pBlock->GetJobType())
    {
        SendAssociationFailure(this, pAck, 3);
        return;
    }
    if (GetMaxLevel() < ASSOCIATION_MIN_LEVEL)
    {
        SendAssociationFailure(this, pAck, 4);
        return;
    }
    *pMsg >> byKind;
    if (byKind == 0)
    {
        DWORD dwNPCID;
        *pMsg >> dwNPCID;
        if (FindTarget(dwNPCID, &pNPC, 0) != 1)
        {
            SendAssociationFailure(this, pAck, 2);
            return;
        }
        if (Util_StrCmpNoCase(pNPC->GetCodeName(), "NPC_SD_M_AREA_MERCHANT") &&
            Util_StrCmpNoCase(pNPC->GetCodeName(), "NPC_SD_M_AREA_HUNTER"))
        {
            if (Util_StrCmpNoCase(pNPC->GetCodeName(), "NPC_SD_T_AREA_THIEF"))
            {
                SendAssociationFailure(this, pAck, 2);
                return;
            }
            if (m_Trijob.GetJobType() == 3 ||
                m_Trijob.GetJobType() == 1)
            {
                SendAssociationFailure(this, pAck, 1);
                return;
            }
        }
        else if (m_Trijob.GetJobType() == 2)
        {
            SendAssociationFailure(this, pAck, 1);
            return;
        }
    }
    else if (byKind != 1)
    {
        BSAssertFail();
        SendAssociationFailure(this, pAck, 0);
        return;
    }
    if (!GetSingleton_CGuildWarManager()->GetReputation(&repFirst, 0))
    {
        BSAssertFail();
        SendAssociationFailure(this, pAck, 0);
        return;
    }
    if (!GetSingleton_CGuildWarManager()->GetReputation(&repSecond, 1))
    {
        BSAssertFail();
        SendAssociationFailure(this, pAck, 0);
        return;
    }
    BYTE byOk = 0;
    pAck->WriteBytes(&byOk, 1);
    WriteReputation(pAck, repFirst);
    WriteReputation(pAck, repSecond);
    SendMsgToPeer(pAck);
}

// sub_51B240 (__thiscall player): the two DWORDs of both association reputations (0xB4E0); a
// failure of the manager asserts and sends nothing.
void CGObjPC::OnAssociationReputationReq(CMsg* /*pMsg*/)
{
    ASSOCIATION_REPUTATION repFirst;
    ASSOCIATION_REPUTATION repSecond;
    memset(&repFirst, 0, sizeof(repFirst));
    memset(&repSecond, 0, sizeof(repSecond));
    if (!g_pGuildWarManager)
        BSAssertFail();
    if (!g_pGuildWarManager->GetReputation(&repFirst, 0))
    {
        BSAssertFail();
        return;
    }
    if (!g_pGuildWarManager)
        BSAssertFail();
    if (!g_pGuildWarManager->GetReputation(&repSecond, 1))
    {
        BSAssertFail();
        return;
    }
    CMsg* pAck = AllocMsgForPeer(MSG_ASSOCIATION_REP_ACK);
    pAck->WriteBytes(&repFirst.dw0C, 4);
    pAck->WriteBytes(&repFirst.dw10, 4);
    pAck->WriteBytes(&repSecond.dw0C, 4);
    pAck->WriteBytes(&repSecond.dw10, 4);
    SendMsgToPeer(pAck);
}

// ---------------------------------------------------------------------------------------------
// Part 43: the reward selection

// sub_51B370 (__thiscall player, request pushed): {ID, count, count x item ID}: the reward items
// chosen for the quest (ID below 10000) or event reward (10000 and up) of the ID go to the NPC
// the player talks to (state 5): slot 80 (ID, 60, item, player) per item, then slot 83 with the
// running menu event or slot 81 (1, 2, player). The menu ends; 0xB515 {1}, or {2, 1} for an
// unknown ID and {2, 2} for a count other than the reward's (+5).
void CGObjPC::OnRewardSelectReq(CMsg* pMsg)
{
    DWORD dwID;
    BYTE byCount;
    *pMsg >> dwID;
    *pMsg >> byCount;
    BYTE byResult = 1;
    BYTE byError = 0;
    BYTE byRewardCount;
    BOOL bFound;
    if (dwID < 10000)
    {
        if (!g_pGameReferenceData)
            BSAssertFail();
        RefQuestReward* pReward =
            ((CReferenceData*)g_pGameReferenceData)->FindQuestReward(dwID);
        bFound = pReward != NULL;
        byRewardCount = pReward ? pReward->b05 : 0;
    }
    else
    {
        if (!g_pGameReferenceData)
            BSAssertFail();
        RefEventRewardRow* pReward =
            ((CReferenceData*)g_pGameReferenceData)->FindEventReward(dwID);
        bFound = pReward != NULL;
        byRewardCount = pReward ? pReward->b05 : 0;
    }
    if (!bFound)
    {
        byResult = 2;
        byError = 1;
    }
    else if (byCount != byRewardCount)
    {
        byResult = 2;
        byError = 2;
    }
    else
    {
        CGObj* pNPC = GetFirstTarget(this);
        if (pNPC && m_pLifeState[6] == 5)
        {
            DWORD dwItem = 0;
            for (int i = byCount; i; --i)
            {
                *pMsg >> dwItem;
                pNPC->RaiseEvent(dwID, 60, dwItem, (DWORD)this);
            }
            DWORD dwMenuEvent = m_adw2018[4];
            if (dwMenuEvent)
                pNPC->RaiseEventSingle(dwMenuEvent, 2, (DWORD)this);
            else
                pNPC->RaiseEvent2(1, 2, this);
        }
    }
    TerminateMenuReq();
    CMsg* pAck = AllocMsgForPeer(0xB515);
    if (byResult == 2)
    {
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&byError, 1);
    }
    else
    {
        BYTE byOk = 1;
        pAck->WriteBytes(&byOk, 1);
    }
    SendMsgToPeer(pAck);
}

WORD CGObjPC::StartOpenMarketSearch()
{
    if (NotifyIfBlocked(1) == 1)
        return OPEN_MARKET_ERROR_STATE;
    if (GetMotionState() == 4)
        ChangeMotion(4);
    vf426();
    m_pLifeState[6] = PC_STATE_OPEN_MARKET_SEARCH;
    return 1;
}

// sub_51B5D0 (player in esi; sub_4DEF00, sub_4DF050, sub_51B610)
void CGObjPC::EndOpenMarketSearch()
{
    m_pLifeState[6] = PC_STATE_NONE;
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    COpenMarketMgr* pMgr = g_pOpenMarketMgr;
    pMgr->RemoveContext((DWORD)GetID64());
}

void CGObjPC::OnOpenMarketSearchEndReq(CMsg* /*pMsg*/)
{
    EndOpenMarketSearch();
    CMsg* pAck = AllocMsgForPeer(MSG_OPEN_MARKET_SEARCH_END_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    SendMsgToPeer(pAck);
}

void CGObjPC::OnFreeBattleTeamReq(CMsg* pMsg)
{
    BYTE byTeam = pMsg->ReadForwardOnly<BYTE>();
    BYTE byCurrentTeam = m_byFreeBattleTeam;
    if (byTeam > FREE_BATTLE_MAX_TEAM)
    {
        RefuseFreeBattle(byTeam, byCurrentTeam);
        return;
    }
    if (m_pLifeState[0x13])
    {
        if (!byTeam)
            SetStateByte13(0);
        else
            RefuseFreeBattle(byTeam, byCurrentTeam);
        return;
    }
    if (byCurrentTeam == byTeam || GetLifeState() != 1)
    {
        RefuseFreeBattle(byTeam, byCurrentTeam);
        return;
    }
    if (WearsJobSuit() == 1)
    {
        SendError(MSG_FREE_BATTLE_ACK, FREE_BATTLE_ERROR_JOB_SUIT);
        return;
    }
    if (IsCasting() || IsMoving() || m_pLifeState[0x0D] == 1)
    {
        RefuseFreeBattle(byTeam, byCurrentTeam);
        return;
    }
    BYTE byState = m_pLifeState[6];
    if (byState == 4 || byState == 2 || byState == 7)
    {
        RefuseFreeBattle(byTeam, byCurrentTeam);
        return;
    }
    GOBJ_POSITION pos;
    GetWorldID(&pos);
    if (GetSingleton_CGameWorldMgr()->IsSiegeWorld(pos.wGameWorldID) == 1 &&
        GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        RefuseFreeBattle(byTeam, byCurrentTeam);
        return;
    }
    if (GetSingleton_CFlagWorldManager()->HasWorld((const DWORD*)&pos) ||
        (GetSingleton_CBattleArenaManager())->IsArenaSlotTimeOver((const DWORD*)&pos) ||
        m_COSManager.m_pRide || m_COSManager.GetCart())
    {
        RefuseFreeBattle(byTeam, byCurrentTeam);
        return;
    }
    StopMove(GetMoveAngle(), 1);
    StartState13Job((void*)(DWORD)byTeam);
    CMsg* pState = GameMsg_Alloc(MSG_FREE_BATTLE_STATE);
    BYTE byKind = 2;
    BYTE byValue = 1;
    BYTE bySeconds = 10;
    pState->WriteBytes(&m_dwGameID, 4);
    pState->WriteBytes(&byKind, 1);
    pState->WriteBytes(&byValue, 1);
    pState->WriteBytes(&bySeconds, 1);
    SendToRegion(this, pState);
}

void CGObjPC::OnCallUserNPCReq(CMsg* pMsg)
{
    DWORD dwNPCID = pMsg->ReadForwardOnly<DWORD>();
    CGObjChar* pNPC = NULL;
    if (FindInteractionNPC(&pNPC, dwNPCID) != 1 ||
        !NPC_HasInteraction(pNPC, NPC_INTERACTION_CALL_A))
    {
        SendRefused(this, pMsg, MSG_CALL_USER_NPC_ACK, CALL_ERROR_INVALID);
        return;
    }
    CMsg* pAck = AllocMsgForPeer(MSG_CALL_USER_NPC_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    SendMsgToPeer(pAck);
}

void CGObjPC::OnPartyCallReq(CMsg* pMsg)
{
    if (!FindCallNPC(pMsg, NPC_INTERACTION_CALL_B))
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_ACK, CALL_ERROR_INVALID);
        return;
    }
    CParty* pParty = m_pParty;
    if (!pParty)
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_ACK, CALL_ERROR_NO_PARTY);
        return;
    }
    void* pMaster = pParty->GetMemberByJID(pParty->GetMasterJID());
    if (!pMaster || GetJID() != PartyMember_GetJID(pMaster))
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_ACK, CALL_ERROR_NOT_MASTER);
        return;
    }
    if ((int)pParty->m_listMember.size() < 2)
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_ACK, CALL_ERROR_FAILED);
        return;
    }
    GetSingleton_COverlappedJobMgr();
    CMsg* pTransaction = Transaction_NewMsg7C00(GetJID(), TRANSACTION_PARTY_CALL);
    if (!pTransaction)
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_ACK, CALL_ERROR_FAILED);
        return;
    }
    GOBJ_POSITION pos;
    pTransaction->WriteBytes(GetWorldID(&pos), 4);
    float fRange = PARTY_CALL_RANGE;
    pTransaction->WriteBytes(&fRange, 4);
    CMainProcess::SendToShardManager(pTransaction);
}

void CGObjPC::OnPartyCallMemberReq(CMsg* pMsg)
{
    DWORD dwJID;
    *pMsg >> dwJID;
    CParty* pParty = m_pParty;
    if (!pParty)
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_MEMBER_ACK, CALL_ERROR_NO_PARTY);
        return;
    }
    void* pMaster = pParty->GetMemberByJID(pParty->GetMasterJID());
    if (!pMaster || GetJID() != PartyMember_GetJID(pMaster))
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_MEMBER_ACK, CALL_ERROR_NOT_MASTER);
        return;
    }
    if (GetJID() == dwJID)
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_MEMBER_ACK, CALL_ERROR_INVALID);
        return;
    }
    // The member count is a DWORD (sub_51BB70); only its low byte is tested here.
    if ((BYTE)pParty->m_listMember.size() < 2)
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_MEMBER_ACK, CALL_ERROR_FAILED);
        return;
    }
    void* pMember = pParty->GetMemberByJID(dwJID);
    if (!pMember)
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_MEMBER_ACK, CALL_ERROR_INVALID);
        return;
    }
    DWORD dwMemberWorld = PartyMember_GetWorldLayer(pMember);
    GOBJ_POSITION pos;
    if (*(const DWORD*)GetWorldID(&pos) == dwMemberWorld)
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_MEMBER_ACK, CALL_ERROR_SAME_WORLD);
        return;
    }
    GetSingleton_CCallUserMgr();
    if (!RequestUserRecall(dwJID))
    {
        SendRefused(this, pMsg, MSG_PARTY_CALL_MEMBER_ACK, CALL_ERROR_FAILED);
        return;
    }
    GetSingleton_CLogBuilder()->LogChar(NULL, this, 0xF4, 0, 0);
}

// sub_51BF10 (__thiscall player, request pushed; part 43): the same relay as 0xBC00 / 0xB51A
// (the party call answers of the shard manager, GObjPC_CallUser.cpp).
void CGObjPC::RelayRequestB51A(CMsg* pMsg)
{
    DWORD dwFirst;
    DWORD dwSecond;
    *pMsg >> dwFirst;
    *pMsg >> dwSecond;
    CMsg* pRelay = BuildRelay(pMsg, dwFirst);
    GetSingleton_CGame();
    GameMsg_SendBC00(pRelay, 0xB51A);
    pMsg->SkipRemaining();
    g_pBSNet->ReleaseMsg(pMsg);
}

// sub_513F20 (text in eax, player in ebx; sub_4154D0, sub_51DE90): a GM command of the player
// goes to the log of the shard manager (0x7808: WORD 0x302C, the JID, the text); nothing for an
// empty text.
void CGObjPC::LogGMCommand(const std::string* pText)
{
    if (pText->empty())
        return;
    CMsg* pMsg = PC_AllocNetMsg();
    pMsg->SetOpcode(0x7808);
    DWORD dwJID = GetJID();
    WORD wKind = 0x302C;
    pMsg->WriteBytes(&wKind, 2);
    pMsg->WriteBytes(&dwJID, 4);
    *pMsg << *pText;
    CMainProcess::SendToShardManager(pMsg);
}

void CGObjPC::OnReturnToSavedPlaceReq(CMsg* pMsg)
{
    if (!FindCallNPC(pMsg, NPC_INTERACTION_RETURN))
    {
        SendRefused(this, pMsg, MSG_RETURN_SAVED_ACK, CALL_ERROR_INVALID);
        return;
    }
    if (QB_IsBlocked(QB_BLOCK_RETURN))
    {
        SendRefused(this, pMsg, MSG_RETURN_SAVED_ACK, CALL_ERROR_FAILED);
        return;
    }
    if (GetLifeState() == 2)
    {
        SendRefused(this, pMsg, MSG_RETURN_SAVED_ACK, CALL_ERROR_DEAD);
        return;
    }
    if (IHaveCart())
    {
        SendRefused(this, pMsg, MSG_RETURN_SAVED_ACK, CALL_ERROR_CART);
        return;
    }
    if (m_pLifeState[6] > 1)
    {
        SendRefused(this, pMsg, MSG_RETURN_SAVED_ACK, CALL_ERROR_FAILED);
        return;
    }
    WORD wRegion;
    Vector3 vPos;
    WORD wWorld;
    GetSavedPlace(&wRegion, &vPos, &wWorld);
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorld);
    if (!GetSingleton_CGameWorldMgr()->CanReturnTo(wWorld) || !pWorld)
    {
        SendRefused(this, pMsg, MSG_RETURN_SAVED_ACK, CALL_ERROR_FAILED);
        return;
    }
    DWORD dwResult = pWorld->CheckEnter(this, 1);
    if (dwResult != 1)
    {
        WORD wError;
        GetSingleton_CGameWorldMgr()->ToErrorCode(&wError, &dwResult);
        SendRefused(this, pMsg, MSG_RETURN_SAVED_ACK, wError);
        return;
    }
    DWORD dwWorldKey = GameWorld_MakeKey(wWorld, 1);
    if (!MoveTo(&dwWorldKey, wRegion, vPos.x, vPos.y, vPos.z, 2))
    {
        SendRefused(this, pMsg, MSG_RETURN_SAVED_ACK, CALL_ERROR_FAILED);
        return;
    }
    CMsg* pAck = AllocMsgForPeer(MSG_RETURN_SAVED_ACK);
    BYTE byOk = 1;
    pAck->WriteBytes(&byOk, 1);
    SendMsgToPeer(pAck);
}

// sub_51D260 (the map +0xB8)
const BYTE* CReferenceData::PickFortressStruct(WORD wValue, BYTE byMode, DWORD dwFortressID)
{
    std::vector<const BYTE*> vecFound;
    RefByIDMap& map = reinterpret_cast<RefByIDMap&>(m_mapTeleport);
    unsigned int nCount = map.size();
    RefByIDMap::iterator it = map.begin();
    for (unsigned int i = 0; i < nCount; ++i, ++it)
    {
        const BYTE* pEntry = it->second;
        const BYTE* pRefObj = *(const BYTE* const*)(pEntry + 0x30);
        WORD wEntryValue = *(const WORD*)(pEntry + 0x48);
        BOOL bMatch = FALSE;
        if (byMode == 1)
        {
            if (!pRefObj)
                continue;
            if (wValue == 1)
            {
                if (!g_pGameReferenceData)
                    BSAssertFail();
                DWORD dwID = g_pGameReferenceData->FindFortressID(*(const std::string*)(pRefObj + 0x164));
                WORD wTypeID = *(const WORD*)(pRefObj + 0x80);
                bMatch = (wTypeID & 2) == 0 && (wTypeID & 0x1C) == 0x10 &&
                         (wTypeID & 0x60) == 0x20 && (wTypeID & 0x780) == 0x80 &&
                         (wTypeID & 0xF800) == 0x800 && wEntryValue == 1 &&
                         dwFortressID == dwID;
            }
            else
            {
                WORD wTypeID = *(const WORD*)(pRefObj + 0x80);
                bMatch = (wTypeID & 2) == 0 && (wTypeID & 0x1C) == 0x10 &&
                         (wTypeID & 0x60) == 0x20 && (wTypeID & 0x780) == 0x80 &&
                         (wTypeID & 0xF800) == 0x800 && wEntryValue == wValue;
            }
        }
        else if (byMode == 2)
        {
            if (!pRefObj)
                continue;
            WORD wTypeID = *(const WORD*)(pRefObj + 0x80);
            bMatch = (wTypeID & 2) == 0 && (wTypeID & 0x1C) == 0x10 &&
                     (wTypeID & 0x60) == 0x20 && (wTypeID & 0x780) == 0x80 &&
                     (wTypeID & 0xF800) == 0x1000 && wEntryValue == wValue;
        }
        else
        {
            BSAssertFail();
            return NULL;
        }
        if (bMatch)
            vecFound.push_back(pEntry);
    }
    // The count is taken as a BYTE.
    BYTE byFound = (BYTE)vecFound.size();
    if (vecFound.empty() || !byFound)
        return NULL;
    BYTE byIndex = (BYTE)(rand() % byFound);
    return vecFound.at(byIndex);
}

// sub_51D0B0 (the map +0xA98)
const BYTE* CReferenceData::FindConfig(const std::string& strName)
{
    RefShardContentConfigMap::iterator it = m_mapShardContentConfig.find(strName);
    if (it == m_mapShardContentConfig.end())
        return NULL;
    return (const BYTE*)it->second;
}

// sub_51CF70
BOOL GameReferenceData_GetConfigIntStr(std::string strName, int* pnValue)
{
    std::string strKey(strName.c_str());
    if (!g_pGameReferenceData)
        BSAssertFail();
    const BYTE* pConfig = g_pGameReferenceData->FindConfig(strKey);
    if (!pConfig)
    {
        BSAssertFail();
        BSAssertFail();
        return FALSE;
    }
    if (!IsSameString(RefParam_Type(pConfig).c_str(), "INT32"))
    {
        BSAssertFail();
        return FALSE;
    }
    *pnValue = atol(RefParam_Value(pConfig).c_str());
    return TRUE;
}

// sub_51CEC0
BOOL GameReferenceData_GetConfigInt(const char* pszName, int* pnValue)
{
    std::string strName(pszName);
    return GameReferenceData_GetConfigIntStr(strName, pnValue);
}

GOBJ_TYPEID_TEST(TypeID_Is3_3_1_8,  FALSE, 3, 3, 1, 8)     // sub_51DC30 (part 43)

// sub_51DC70 (TypeID in eax; part 43, sub_510980): TypeID 3-3-12 with TypeID4 1, 2 or 3.
BOOL TypeID_Is3_3_12_1to3(const WORD* pwTypeID)
{
    WORD wTypeID = *pwTypeID;
    if (!TypeID_Is(wTypeID, FALSE, 3, 3, 12, -1))
        return FALSE;
    WORD wTID4 = (WORD)(wTypeID >> 11);
    return wTID4 == 1 || wTID4 == 2 || wTID4 == 3;
}

// ---------------------------------------------------------------------------------------------
// Part 43

void* CGuildManager::FindGuildByName(const std::string& strName)
{
    typedef stdext::hash_map<std::string, void*> GuildNameMap;
    GuildNameMap& map = *(GuildNameMap*)((BYTE*)this + 0x2C);
    GuildNameMap::iterator it = map.find(strName);
    if (it == map.end())
        return NULL;
    return it->second;
}

// sub_51DD90 (part 43)
CGObjPC* CGame::FindPCByName2(const char* pszName)
{
    GamePCNameMap::iterator it = m_mapPCByName2.find(std::string(pszName));
    if (it == m_mapPCByName2.end())
        return NULL;
    return it->second;
}

#undef GOBJ_TYPEID_TEST
