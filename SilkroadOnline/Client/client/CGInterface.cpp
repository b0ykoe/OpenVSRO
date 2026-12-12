#include "NavMesh_new/RegionManagerBody.h"   // IRegionManager / g_pRegionManager (winsock2.h before windows.h)
#include "CAlramGuideMgrWnd.h"
#include "CIFGuildMasterElection.h"
#include "CIFCOSManager.h"
#include "CIFJobAlias.h"
#include "CIFJobContributionRank.h"
#include "CIFCompositeItemWnd.h"
#include "CIFNotify.h"
#include "CIFTimerSummonedMob.h"
#include "CIFSkillWithdrawal.h"
#include "CIFPlayerMiniInfo.h"                  // the player info window (11)
#include "CIFRequestGuildWar.h"                 // the guild war dialog (59)
#include "CIFMainPopup.h"
#include "CIFParty.h"
#include "CIFApprenticeShip.h"                   // the main popup's apprenticeship panel (77)
#include "CIFApprenticeShipHonorRanking.h"
#include "CIFPartyMatch.h"
#include "CIFQuickPartyWnd.h"
#include "CIFEquipment.h"
#include "CIFInventory.h"
#include "CGInterface.h"
#include "PickObjectAtScreenPosition.h"
#include "CIFJobRank.h"
#include "CGuildManager.h"                   // g_guildManager (0x00EEEF70)
#include "SFortressGuildInfo.h"              // AddFortressGuild
#include "CIFChatViewer.h"
#include "CIFCOS.h"
#include "CCameraWorking.h"
#include "CMessageTipManager.h"
#include "ItemReuseDelayManager.h"
#include "SkillCoolTimeManager.h"
#include "AutoPotion.h"
#include "SGroupWorldConfig.h"
#include "ReuseDelay.h"                         // REUSE_DELAY_KIND_ITEM
#include "CSOItem.h"
#include "CIFMessageBox.h"                      // g_CIFMessageBoxRuntimeClass
#include "CIFMentorMatch.h"                     // the mentor match window (153)
#include "CIFMinimap.h"                         // the minimap (control 10)
#include "CIFNewItemMall.h"                     // the new item mall window (167)
#include "CIFNewItemMallShopSlot.h"              // FindMallItem
#include "CIFChangePlayerModel.h"                // the skin change window (54)
#include "CIFWholeChat.h"                        // the global chat window (56)
#include "CIFDurabilityErr.h"                    // the durability warning (34)
#include "CIFPrevJobInfo.h"                      // the previous job levels (66)
#include "CIFQuestInfo.h"                        // the quest report window
#include "CIFTimeDrivenWnd.h"                    // the timed message box
#include "CIFGameGuide.h"                       // the game guide (32): SetSidePanelState
#include "CIFGuildNotifyWrite.h"                 // the notice editor (47)
#include "CIFQuestReward.h"                      // the quest reward window (38)
#include "CIFDelayGaugeBoard.h"
#include "CIFTargetWindow.h"                     // the target window (16)
#include "CIFFade.h"                             // the root fade window
#include "CImitationObj.h"                       // the fortress preview objects
#include "SEventZoneRecord.h"
#include "CIFAction.h"                           // the action panel (main popup 74)
#include "CIFRegionView.h"                       // the region title (83)
#include "CIFSystemMessage.h"                    // the system message window (68)
#include "CIFChatModule.h"                      // AppendWindowRefChat
#include "CNInterfaceResource.h"                // g_NInterfaceResource: the NIF panels
#include "CNIFWnd.h"
#include "CNIFEnchantWnd.h"
#include "CNIFAlchemyWnd.h"
#include "CNIFFreeBattlePvp.h"
#include "CNIFOpenMarket.h"
#include "CNIFOpenMarketSearchWnd.h"
#include "CNIFOpenMarketRegistrationWnd.h"
#include "CNIFOpenMarketBalanceWnd.h"
#include "CNIFServerEvent.h"
#include "CNIFSocketWnd.h"
#include "CNIFWorldMap.h"
#include "CNIFStallNetwork.h"
#include "CNIFUnderMenuBar.h"
#include "CCameraSlid.h"
#include "CGEffSoundBody.h"                     // g_pSoundBody
#include "CGlobalDataManager.h"                 // g_GlobalDataManager
#include "Data/CSkillData.h"                    // SSkillRecord (ApplySkillReuseDelay)
#include "Landscape/MapEngine/SWorld.h"         // g_World (accessor 0x9EDD60 inlined; PickWorldPosition)
#include "CCharacterDependentData.h"            // g_charDependentData
#include "ClientOptions.h"                      // FillDefaultHotkeyVKs / LoadClientOptions
#include "CGame.h"                              // GetCurrentDisplayConfig, the option sets
#include "CControler.h"                         // g_pControler
#include "CICPlayer.h"                          // g_pLocalPlayer
#include "CQuestManager.h"
#include "CNIFQuest.h"
#include "CNIFMiniQuestWnd.h"
#include "SQuestInfo.h"
#include "CIODecal.h"                           // the selection marker
#include "CBattleArenaMgr.h"                    // m_pBattleArena
#include "gfx/gfxmainframe/FrameTime.h"         // g_fElapsedTime
#include "CCOSDataMgr.h"                        // the local player's COS list (SetSelectedTarget)
#include "CIItem.h"                             // g_CIItemRuntimeClass
#include "CICMonster.h"                         // g_CICMonsterRuntimeClass
#include "CICCos.h"                             // g_CICCosRuntimeClass
#include "CICUser.h"                            // g_CICUserRuntimeClass
#include "CICMonsterNPC.h"                      // g_CICMonsterNPCRuntimeClass
#include "BSLib/BSDebug.h"                      // BSAssertDialog
#include "CIFStretchWnd.h"                      // the notice lines' frames (LoadEdgeTextures)
#include "CIFHelperBubbleWindow.h"
#include "CIFStoreForPackage.h"                   // the NPC store (window 15)
#include "CIFStall.h"                             // the stall window (33)
#include "CIFExchange.h"                          // the exchange window (26)
#include "CGFXVideo3d.h"                        // g_pCamera
#include "CTextStringManager.h"                 // g_TextStringManager
#include "CPSMission.h"                         // g_pGameProcess (0x00EED870)
#include "CInterfaceNetSender.h"           // g_InterfaceNetSender (0x00EECBF4)
#include "CIFSkill.h"                           // RefreshHudAfterAction
#include "CIFSkillRemovalBox.h"
#include "CIF_NPCWindow.h"                      // the NPC window (control 30)
#include "CIFFortressMakeItemWnd.h"                // the fortress item-making window (304)
#include "CIFStorageRoom.h"                     // the storage windows (19 / 145)
#include "CICATStruct.h"                        // g_CICATStructRuntimeClass
#include "CICGuard.h"                           // g_CICGuardRuntimeClass
#include "CICNPC.h"                             // g_CICNPCRuntimeClass
#include "CITeleportGate.h"                     // g_CITeleportGateRuntimeClass
#include "Data/CRefShopGroupData.h"            // the item mall shop group
#include "Data/CCharacterData.h"                // SCharacterRecord (the ridden COS)
#include "MsgStreamBuffer.h"                    // CMsgStreamBuffer
#include "StringConvert.h"                      // WideToLString
#include "SItemOperation.h"                     // the item operation request (0x7034)
#include "TypeID.h"                             // STypeID
#include "Data/CItemData.h"                     // SItemRecord
#include "CSOPackageItem.h"                     // the package of a pending purchase
#include "CMallItemData.h"                      // the mall item of a pending purchase
#include "CIFMagicStateBoard.h"                  // the magic state board (window 22)
#include "Data/CRefPackageItemData.h"            // its payment devices
#include "CEntityManager.h"                     // g_pEntityManager
#include "CGFXMainFrame.h"                      // g_pMainFrame (the current process)
#include "CProcess.h"                           // CProcess::DispatchToHandlers
#include <imm.h>                                // ImmGetContext / ImmSetConversionStatus
#include "GFXFileManager/FileManager.h"         // IFileManager (config\command.txt)
#include "gfx/gfxmainframe/StringLineReaderW.h" // CStringLineReaderW
#include "gfx/gfxmainframe/StringProcessW.h"    // CStringProcessW
#include "gfx/gfxmainframe/StringSeparatorsW.h" // STRING_SEPARATORS_W
#include "SGWndRuntimeClass.h"
#include "EngineCommon/MemPoolManager.h"        // MemCacheAlloc / MemCacheFree
#include <stdlib.h>                             // free
#include "CSkillRunTimeManager.h"
#include <new>                                  // placement new
#include "CPreUseItem.h"
#include <stdio.h>                              // vswprintf_s
#include <stdarg.h>
#include "NavPlaceMath.h"                       // the free navigation helpers (0x9EC850 .. 0x9ED850)
#include "NearestItemSearch.h"                  // FindNearestItemId (0x9E18F0)
#include "CCObjAnimation.h"                     // ScreenToWorldRay (0xA5ADE0)
#include <math.h>                               // sin
#include "CNIFBlockWnd.h"                       // the chat block list (LeaveGame)
#include "CIFConsole.h"                         // g_Game.m_pConsole
#include "CIFSupporterChatWnd.h"                // window 161
#include "CEquipStateImg.h"                     // window 157
#include "CIFQuickPartySlot.h"
#include "CPSOuterInterface.h"                  // m_nEntryMode of the next process
#include "CPSQuit.h"                            // g_CPSQuitRuntimeClass
#include "CPSTitle.h"                           // g_CPSTitleRuntimeClass
#include "CPSilkroad.h"                         // g_nOuterScreenFlag
#include "ClientNet.h"                          // g_pClientNet
#include "CDropItemManager.h"                   // g_DropItemManager
#include "CIEntity.h"
#include "SMovementCtl.h"                       // g_pLocalMovementOwner
#include "SBuybackItem.h"                       // the transient item list entries
#include "CNIFFreeBattlePvpSlot.h"               // the cape boxes (RefreshPlayerActionState)
#include "CIFCameraDataWnd.h"                   // the debug camera keys
#include "CCamerWorkingObject.h"
#include "CCameraScenario.h"
#include "CIFSkillPracticeBox.h"                // CreatePracticeBox
#include "CIFSkillRemovalBox.h"
#include "ClientMsg.h"                          // DispatchOptionalClientCallback
#include "BSNet/CClassLink.h"                   // the CICharactor list (FindNextTarget)
#include "SAbnormalState.h"
#include "CIFEventGuide.h"                      // ShowGameGuideOrIcon
#include "CIFExtQuickSlot.h"
#include <strsafe.h>                            // StringCchPrintfA (last: it deprecates the unsafe CRT names)
#include "NavPlaceMath.h"                // the free navigation helpers (0x9EC850 .. 0x9ED850)
#include "IndexedBitmap.h"                   // BmpToPaletteIndices
#include "CNIFEventWord.h"                      // NIF 178 (InitializeGameWindows)
#include "CIFEventGate.h"                       // g_CIFEventGateRuntimeClass
#include "CIFMallNotifyWnd.h"                   // g_CIFMallNotifyWndRuntimeClass
#include "SPendingQuickSlot.h"                  // g_bPendingQuickSlotsDiscarded
#include "CNIFGuildWnd.h"                       // the hostile guild tab (OnTimer 13)
#include "CNIFHostileGuild.h"
#include "CNIFLetter.h"                         // the letter window (OnTimer 25)
#include "CIFSlotWithHelp.h"                    // the pending sale slot (HandleMessageBoxResult)

// Module statics of ICPlayer.cpp: the auto potion settings of the character (CNetProcessIn::
// ReadCharacterOptionWords writes them).
extern WORD  g_wPlayerUnknownEF1B70;             // 0x00EF1B70
extern WORD  g_wPlayerUnknownEF1B72;             // 0x00EF1B72
extern WORD  g_wPlayerUnknownEF1B74;             // 0x00EF1B74
extern BYTE  g_byPlayerUnknownEF1B76;            // 0x00EF1B76

// --- unported owned objects (constructors / scalar deleting destructors) ---


// The message map of CGInterface (0xDB8D30, entries filled by 0xD71100: OnChar 0x78B660, OnKeyDown
// 0x780610, OnKeyUp 0x77D8D0, HandleMessageBoxResult 0x788840).
BEGIN_MSGMAP(CGInterface, CIFWnd)
    MSGMAP_ENTRY(0x102, 0x0, 0, 0, MSGSIG_I_WPARAM_LOWORD_LPARAM, CGInterface::OnChar)             // 0x78B660
    MSGMAP_ENTRY(0x100, 0x0, 0, 0, MSGSIG_I_WPARAM_LOWORD_LPARAM, CGInterface::OnKeyDown)          // 0x780610
    MSGMAP_ENTRY(0x101, 0x0, 0, 0, MSGSIG_I_WPARAM_LOWORD_LPARAM, CGInterface::OnKeyUp)            // 0x77D8D0
    MSGMAP_ENTRY(0x8077, 0x0, 0, 0, MSGSIG_V_WPARAM_LPARAM, CGInterface::HandleMessageBoxResult)   // 0x788840
END_MSGMAP()

CGInterface* g_pCGInterface = NULL;   // 0x0110F80C
// 0x00EB6A48 (initially 1): a plain left click on a pick-up window makes it the drag window; only
// while the default cursor shows (CGInterface::SetCursor).
int g_bClickToDrag = 1;


// --- runtime-class record (built by the unported class-registration code) ---
// 0x00EEC014: "CGInterface", sizeof 0x854, base CIFWnd.
SGWndRuntimeClass g_CGInterfaceRuntimeClass("CGInterface",
                                            CGInterface::CreateObject,
                                            CGInterface::DestroyObject,
                                            &g_CIFWndRuntimeClass,
                                            sizeof(CGInterface), 0);

namespace
{
    const int  KEY_BINDING_COUNT       = 33;
    const int  CONTROL_SYSTEM_MESSAGE  = 68;
    const int  CONTROL_QUEST_INFO      = 45;
    const int  CONTROL_WINDOW_55       = 55;
    const int  CONTROL_NPC_WINDOW      = 30;
    const int  CONTROL_WINDOW_99       = 99;
    const int  CONTROL_CHECK_CONFIRM   = 101;
    const int  CONTROL_ALARM_GUIDE     = 158;
    const DWORD TIMER_11               = 11;
    const DWORD TIMER_CAMERA_TWEEN_A   = 4;
    const DWORD TIMER_CAMERA_TWEEN_B   = 5;
    const DWORD TIMER_22               = 22;
    const DWORD TIMER_23               = 23;      // SetTimer23 / OnTimer: the counter decrements
    const DWORD TIMER_ITEM_MOVE_PENDING = 10;    // SetItemMovePending: the answer wait
    const DWORD ITEM_MOVE_PENDING_MS   = 3000;
    const int  CONTROL_PLAYER_MINI_INFO = 11;
    const int  CONTROL_QUICK_PARTY     = 24;
    const int  CONTROL_MAIN_POPUP      = 25;
    const int  CONTROL_COS_MANAGER     = 39;
    const int  CONTROL_CHAT_VIEWER     = 1;
    const int  CONTROL_OVERLAY_20      = 20;
    const int  CONTROL_OVERLAY_32      = 32;
    const int  CONTROL_OVERLAY_97      = 97;
    const int  EQUIP_SLOT_6            = 6;
    const DWORD CACHED_INDEX_EMPTY     = 47;   // m_dw61C without an item in equipment slot 6
    const int  CHAT_FORMAT_CHARS       = 1024;
    // byte_DB9520 (CP949: "the same command already exists (%d,%s)").
    const char s_szDuplicateCommand[]  = "\xb0\xb0\xc0\xba \xc4\xbf\xb8\xc7\xb5\xe5\xb0\xa1 \xc1\xb8\xc0\xe7 "
                                         "\xc7\xd1\xb4\xd9(%d,%s)";
    const int  DUPLICATE_COMMAND_LINE  = 3946;   // GInterface.cpp line of that assert
    // OnCreate
    const int  ROOT_WIDTH              = 1600;
    const int  ROOT_HEIGHT             = 1200;
    const int  ROOT_CONTROL_ID         = 0x10000000;
    const D3DCOLOR ROOT_FADE_COLOR     = 0xFF000000;
    const int  MAIN_POPUP_ASSERT_LINE  = 747;
    const int  CREATE_AFTER_TELEPORT   = 2;
    const DWORD STARTING_MSG_COLOR     = 0xFFDBC99B;
    const int  NOTIFY_20_Y             = 100;
    const int  NOTIFY_35_Y             = 130;
    const int  NOTIFY_42_Y             = 160;
    const int  CONTROL_WINDOW_16       = 16;
    const int  CONTROL_WINDOW_19       = 19;
    const int  CONTROL_WINDOW_23       = 23;
    const int  CONTROL_MESSAGE_BOX     = 31;
    const int  CONTROL_WINDOW_83       = 83;
    const int  CONTROL_WINDOW_103      = 103;
    const int  CONTROL_WINDOW_161      = 161;
    const int  CONTROL_WINDOW_410      = 410;
    const int  CONTROL_QUICK_STATE     = 420;
    const int  CONTROL_QUICK_STATE_HALF = 421;
    // Setting\wndpos.dat: version, a reserved dword, the resolution, then (x, y) of these windows.
    const DWORD WNDPOS_FILE_VERSION    = 3;
    const int  s_anSavedWndIds[]       = { 25, 15, 19, 26, 28, 120, 32, 44, 135, 133 };
    // The texture slots of the selection marker (InitializeGameWindows loads slots 0..3).
    const int  DECAL_SLOT_OBJECT       = 1;
    const int  DECAL_SLOT_USER         = 2;
    const int  DECAL_SLOT_MONSTER      = 3;
    const BYTE COS_TYPE_4              = 4;   // SCOSInfo::byType whose panel entry is CCOSDataMgr::m_dwField14
    const int  CONTROL_NOTIFY          = 35;
    const int  CONTROL_NOTIFY_42       = 42;
    const int  GUIDE_LETTER_ALARM      = 55;
    const int  GUIDE_BEGINNER          = 30006;
    const int  GUIDE_MODE_TOGGLE       = 165;
    const int  GUIDE_ACHIEVEMENT       = 179;
    const int  GUIDE_OPEN_MARKET       = 198;
    const int  FR_PVP_RIGHT_MARGIN     = 207;
    const int  FR_PVP_TOP              = 77;
    const int  SYSTEM_MESSAGE_FORMAT_CHARS = 1024;
    const int  TEXT_ROW_LIST_COUNT     = 3;
    const int  WND177_CHILD_646        = 646;
    const int  WND177_CHILD_700        = 700;

    const char* const s_szSourceFile   = "D:\\vss-od\\Silkroad\\Client\\client\\GInterface.cpp";

    const int   SYSTEM_MESSAGE_ALPHA   = 0xFF;
    const int   SYSTEM_MESSAGE_NOTICE  = 6;
    const DWORD COLOR_NOTICE           = 0xFFBACFF2;
    const DWORD COLOR_DEFAULT          = 0xFFDBC99B;

    const char* const s_szCreateSection = "Create";

    // The window ids: m_windows keys (CGInterface::FindValueByKey) and the g_NInterfaceResource panels.
    const int   WND_EVENT_VALUE_16         = 16;   // the window whose value some scrolls send (GetWnd16Value)
    const int   WND_NPC_STORE              = 15;   // CIFStoreForPackage
    const int   WND_STORAGE                = 19;   // CIFStorageRoom
    const int   WND_MAGIC_STATE_22         = 22;   // CIFMagicStateBoard
    const int   WND_23                     = 23;
    const int   WND_EXCHANGE               = 26;
    const int   WND_NPC                    = 30;
    const int   WND_GAME_GUIDE             = 32;
    const int   WND_STALL                  = 33;
    const int   WND_COMPOSITE_ITEM         = 36;
    const int   WND_QUEST_REWARD           = 38;
    const int   WND_BUSY_40                = 40;
    const int   WND_SKILL_WITHDRAWAL       = 43;
    const int   WND_GUILD_NOTIFY_WRITE     = 47;
    const int   WND_GUILD_LEVEL_UP         = 49;
    const int   WND_PLAYER_MODEL_CHANGE    = 54;
    const int   WND_WHOLE_CHAT             = 56;
    const int   WND_GUILD_MASTER_ELECTION  = 57;
    const int   WND_GUILD_MASTER_LEAVE     = 58;
    const int   WND_REQUEST_GUILD_WAR      = 59;
    const int   WND_JOB_ALIAS              = 63;
    const int   WND_JOB_ACTIVE_RANK        = 64;
    const int   WND_JOB_CONTRIBUTION_RANK  = 65;
    const int   WND_PREV_JOB_INFO          = 66;
    const int   WND_SPECIALTY_DEAL         = 67;
    const int   WND_SYSTEM_MENU            = 98;
    const int   WND_COS                    = 120;
    const int   WND_PARTY_MATCH            = 130;
    const int   WND_PARTY_MATCH_REQ_JOIN   = 131;
    const int   WND_GUILD_SUMMON_REQ       = 132;
    const int   WND_EXT_QUICK_SLOT         = 133;
    const int   WND_AUTO_POTION            = 135;
    const int   WND_GHACHA                 = 140;
    const int   WND_GUILD_STORAGE          = 145;
    const int   WND_SUMMONED_MOB_TIMER     = 151;
    const int   WND_MENTOR_MATCH           = 153;
    const DWORD TIMER_LOGOUT_COUNTDOWN     = 9;     // StartLogoutCountdown / OnTimer
    const int   WND_HONOR_RANK             = 154;
    const int   WND_APPRENTICESHIP_JUDGE   = 155;
    const int   WND_GRANT_MAGIC_ATTRIBUTE  = 156;
    const int   WND_NEW_ITEM_MALL          = 167;
    const int   WND_TAX_MANAGEMENT         = 300;
    const int   WND_FORTRESS_MAP           = 301;
    const int   WND_FORTRESS_BUSINESS      = 302;
    const int   WND_FORTRESS_WAR_APPLY     = 303;
    const int   WND_FORTRESS_MAKE_ITEM     = 304;

    const DWORD NIF_WORLD_MAP              = 28;
    const DWORD NIF_QUEST_LIST             = 76;
    const DWORD NIF_MINI_QUEST             = 173;
    const DWORD NIF_STALL_NETWORK          = 150;
    const DWORD NIF_REPUTATION             = 166;
    const DWORD NIF_ENCHANT                = 168;
    const DWORD NIF_SOCKET                 = 172;
    const DWORD NIF_UNDER_MENU_BAR         = 175;
    const DWORD NIF_COMMUNITY              = 176;
    const DWORD NIF_WINDOW_177             = 177;
    const DWORD NIF_SERVER_EVENT           = 180;
    const DWORD NIF_FR_PVP                 = 187;
    const DWORD NIF_QUEST_RE               = 188;
    const DWORD NIF_189                    = 189;
    const DWORD NIF_OPEN_MARKET_WND        = 190;
    const DWORD NIF_OPEN_MARKET            = 197;
}

// 0x78D050
CGInterface::CGInterface()   // : CIFWnd() (0x654520)
{
    // The containers (+0x458 .. +0x848) and m_navDeadreckon (0x9EB200) construct themselves; the
    // original then clears a few again.

    m_afCameraOffset[0] = 0.0f;
    m_byChatSequence = 0;
    m_afCameraOffset[1] = 0.0f;
    m_bInterfaceOption = 0;
    m_afCameraOffset[2] = 0.0f;
    m_nSlotFrame = 0;
    m_pMainPopupWnd = NULL;
    g_pCGInterface = this;
    m_f7D0 = 100.0f;
    m_by7CD = 0;
    m_afCameraMotion[0] = 0.0f;
    m_by7CC = 0;
    m_afCameraMotion[2] = 0.0f;
    m_nCameraMode = 0;
    m_afCameraMotion[3] = 0.0f;
    m_by7D4 = 0;
    m_afCameraMotion[4] = 0.0f;
    m_bCameraFlag3CE = 0;
    m_afCameraMotion[1] = 0.0f;
    m_dw7D8 = 0;
    m_bWheelEnabled = 1;
    m_bCameraFlag3CD = 0;
    m_pCameraWorking = new CCameraWorking();
    m_by7DC = 0;
    m_set4FC.clear();
    m_f418 = 0.0f;
    m_f41C = 0.0f;
    m_f3F0 = 0.0f;
    m_f3F8 = 50.0f;
    m_n7B0 = -1;
    m_by4F8 = 0;
    m_dw4AC = 0;
    m_dw4B0 = 0;
    m_dw73C = 0;
    m_by79C = 0;
    m_n7A0 = 64;
    m_dw7A4 = 0;
    m_dw7A8 = 0;
    m_dw790 = 0;
    m_bHideStatusBars = 0;
    m_nCursorOverride = -1;
    m_dwShownAbnormalMask = 0;
    m_nMouseX = 0;
    m_nMouseY = 0;
    m_by3CC = 1;
    m_adwTimerState[0] = 0;
    m_dw420 = 0;
    m_adwTimerState[1] = 0;
    m_adwTimerState[2] = 0;
    m_adwTimerState[3] = 0;
    m_by424 = 0;
    m_by7B4 = 0;
    m_by7B5 = 0;
    m_by7B6 = 0;
    m_by508 = 0;
    m_dw738 = 0;
    m_nDefaultCursor = 0;
    m_by509 = 0;
    m_bSelectRequested = 0;
    m_pMessageBox = NULL;
    m_nScreenX = 200;
    m_nScreenY = 200;
    m_by3F4 = 0;
    m_by620 = 0;
    m_dw4F4 = 0;
    m_bCountdownActive = 0;
    m_dwCountdownDeadline = 0x7FFFFFFF;

    m_pSkillCoolTime = new CSkillCoolTimeManager();
    m_pItemReuseDelay = new CItemReuseDelayManager();
    m_pSkillRunTime = new CSkillRunTimeManager();   // operator new(0x24) + 0x9C0320
    m_pTargetingObject = NULL;
    if ( void* pMemory = MemCacheAlloc(sizeof(CPreUseItem)) )
        m_pTargetingObject = new (pMemory) CPreUseItem();
    m_f63C = 20.0f;
    m_f638 = 40.0f;
    m_dwLastSimpleMsgBoxId = 0;
    m_bTimer13Active = 0;
    m_pHelperBubble = NULL;
    m_pWnd103 = NULL;
    m_by648 = 0xFF;

    FillDefaultHotkeyVKs(m_adwPrimaryKeyBinding, KEY_BINDING_COUNT);
    FillDefaultHotkeyVKs(m_adwSecondaryKeyBinding, KEY_BINDING_COUNT);
    LoadControlSettings();

    m_pMessageTip = new CMessageTipManager();
    m_apWindowRef[0] = NULL;
    m_apWindowRef[1] = NULL;
    if ( !m_listChatHistory.empty() )
        m_listChatHistory.clear();
    m_nChatHistoryCount = 0;
    m_adwArrowKey[0] = 0;
    m_adwArrowKey[1] = 0;
    m_adwArrowKey[2] = 0;
    m_pAutoPotion = new CAutoPotion();
    for ( int i = 0; i < 3; ++i )
        m_alistTextA[i].clear();
    for ( int i = 0; i < 3; ++i )
        m_alistTextB[i].clear();
    m_pCrestImage = NULL;
    m_listPendingActions.clear();
    m_listTransientItems.clear();
    m_by64B = 0;
    m_pWnd161 = NULL;
    m_pQuickStateWnd = NULL;
    m_pQuickStateHalfWnd = NULL;
    m_wPlaySeconds = 0;
    m_bEventGatesCreated = 0;
    m_nTargetingMode = 0;
    m_nTargetingContext = -1;
    m_by7B7 = 0;
    m_dw814 = 0;
    m_pPendingItemRecord = NULL;
    m_pWnd410 = NULL;
    m_bInputLock = 0;
    m_pCameraDataWnd = NULL;
    m_bDragging = 0;
    m_bDragMoved = 0;
    m_ptDragStart.x = 0;
    m_ptDragStart.y = 0;
    m_pBattleArena = NULL;
    m_pOpenMarket = NULL;
    m_pOpenMarketRegister = NULL;
    m_pOpenMarketBalance = NULL;
    m_nCapeBlinkTicks = 0;
    m_dw70C = 0;
}

// 0x78C210 (scalar deleting 0x78D870, CTextBoard thunk 0x78C8F0)
CGInterface::~CGInterface()
{
    PlayEventMusic(-1, NULL);
    g_pSoundBody->SelectEnvironmentSoundSet(NULL);
    delete m_pCameraWorking;
    g_pCGInterface = NULL;

    delete m_pSkillCoolTime;
    m_pSkillCoolTime = NULL;
    delete m_pItemReuseDelay;
    m_pItemReuseDelay = NULL;
    if ( m_pSkillRunTime )
    {
        delete m_pSkillRunTime;   // scalar deleting destructor 0x9C03C0
        m_pSkillRunTime = NULL;
    }
    delete m_pMessageTip;
    m_pMessageTip = NULL;
    if ( m_pTargetingObject )
    {
        // Slot 2 of the CPreUseItem (scalar deleting, MemCacheFree).
        m_pTargetingObject->~CPreUseItem();
        MemCacheFree(m_pTargetingObject);
        m_pTargetingObject = NULL;
    }
    delete m_pAutoPotion;
    m_pAutoPotion = NULL;

    for ( LList<CSOItem*>::Type::iterator it = m_listTransientItems.begin();
          it != m_listTransientItems.end(); ++it )
    {
        delete *it;   // ~CSOItem (0x8BEDD0) + free
    }
    m_listTransientItems.clear();

    // m_navDeadreckon (0x9EB110), the remaining containers, the message box manager, m_windows and CIFWnd
    // destruct implicitly.
}

// 0x78D890
CGInterface* CGInterface::CreateObject()
{
    void* pBlock = MemCacheAlloc(sizeof(CGInterface));
    if ( !pBlock )
        return NULL;
    return new (pBlock) CGInterface();
}

// 0x777690
void CGInterface::DestroyObject(CGInterface* pObject)
{
    // The original calls the scalar deleting destructor (slot 2) with flags 1.
    if ( pObject )
    {
        pObject->~CGInterface();
        MemCacheFree(pObject);
    }
}

// slot 0 (0x78C8E0)
void* CGInterface::GetClassMetadataAddress()
{
    return &g_CGInterfaceRuntimeClass;
}

// slot 1 (0x78C900): the dword at record+0x0C (0xEEC020).
int CGInterface::GetClassMetadataValue()
{
    return (int)g_CGInterfaceRuntimeClass.pParent;
}

// slot 3 (0x7778A0)
void* CGInterface::GetSharedDispatchMetadata()
{
    return &g_CGInterfaceMessageMap;
}

// slot 11 (0x787B60): leave the game interface: clear the entry map, delete the object at +0x450,
// clear the party and the global entry values, and destroy the panels of the layout.
char CGInterface::OnDestroy()
{
    ClearGuilds();
    delete m_pCameraSlid;   // vslot 0, flags 1; the pointer is not cleared
    g_charDependentData.ClearPartyMembers();
    g_GlobalDataManager.ResetEventStates();
    m_windows.DestroyControlsFromLayout(LString(s_szCreateSection));
    return 1;
}

// --- panels by control id ---

// 0x798D10
CIFWnd* CGInterface::FindWindow98()
{
    return m_windows.FindValueByKey(WND_SYSTEM_MENU, true);
}

// 0x798D40
CIFWnd* CGInterface::GetNpcWindow()
{
    return m_windows.FindValueByKey(CONTROL_NPC_WINDOW, true);
}

// 0x798D50
CIFWnd* CGInterface::GetWindow99()
{
    return m_windows.FindValueByKey(CONTROL_WINDOW_99, true);
}

// 0x799560
CIFWnd* CGInterface::GetWindow55()
{
    return m_windows.FindValueByKey(CONTROL_WINDOW_55, true);
}

// 0x7995A0
CIFWnd* CGInterface::GetQuestInfoWindow()
{
    return m_windows.FindValueByKey(CONTROL_QUEST_INFO, true);
}

// 0x799630
CIFWnd* CGInterface::GetChatViewer()
{
    return m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true);
}

// 0x7996E0
CIFWnd* CGInterface::GetCheckConfirmWindow()
{
    return m_windows.FindValueByKey(CONTROL_CHECK_CONFIRM, true);
}

// 0x799770
CIFWnd* CGInterface::GetWnd300()
{
    return m_windows.FindValueByKey(WND_TAX_MANAGEMENT, true);
}

// 0x799750
CIFWnd* CGInterface::GetWnd301()
{
    return m_windows.FindValueByKey(WND_FORTRESS_MAP, true);
}

// 0x7997D0
CIFWnd* CGInterface::GetWnd304()
{
    return m_windows.FindValueByKey(WND_FORTRESS_MAKE_ITEM, true);
}

// 0x799360
CIFWnd* CGInterface::GetCosManagerWnd()
{
    return m_windows.FindValueByKey(CONTROL_COS_MANAGER, true);
}

// 0x7995E0
CIFWnd* CGInterface::GetNewItemMallWnd()
{
    return m_windows.FindValueByKey(WND_NEW_ITEM_MALL, true);
}

// 0x799840
CIFWnd* CGInterface::GetExtQuickSlotWnd()
{
    return m_windows.FindValueByKey(WND_EXT_QUICK_SLOT, true);
}

// 0x799900
CGWnd* CGInterface::GetAlarmGuideManager()
{
    return m_windows.FindValueByKey(CONTROL_ALARM_GUIDE, true);
}

// 0x799920: the NIF world map (interface 28).
CGWnd* CGInterface::GetWorldMapWnd()
{
    return g_NInterfaceResource.GetInterface(NIF_WORLD_MAP);
}

// 0x7999C0
void CGInterface::SetItemMovePending(BYTE bPending)
{
    CIFSlotWithHelp::SetItemOperationLocked(bPending);
    KillTimer(TIMER_ITEM_MOVE_PENDING);
    if ( bPending )
        AddTimer(TIMER_ITEM_MOVE_PENDING, ITEM_MOVE_PENDING_MS);
}

// 0x799510: the NIF community window (interface 176).
CGWnd* CGInterface::GetCommunityWnd()
{
    return g_NInterfaceResource.GetInterface(NIF_COMMUNITY);
}

// --- small members ---

// 0x7789F0
BYTE CGInterface::SetWindowReference(CGWnd* pWnd, BYTE byIndex)
{
    m_apWindowRef[byIndex] = pWnd;
    return byIndex;
}

// 0x7787E0
void CGInterface::ClearMessageBoxReference(CObj* pWnd)
{
    if ( pWnd->IsKindOf(&g_CIFMessageBoxRuntimeClass) )
        m_pMessageBox = NULL;
}

// 0x778910
void CGInterface::ApplySkillReuseDelay(DWORD dwSkillId)
{
    m_pSkillCoolTime->AddSkillCooldown(dwSkillId);
    SSkillRecord* pSkill = g_GlobalDataManager.GetSkillData(dwSkillId);
    if ( pSkill->byCoolTimeGroup )
        m_pItemReuseDelay->AddGroupDelay(pSkill->byCoolTimeGroup, pSkill->nActionReuseDelay,
                                         pSkill->nActionReuseDelay);
}

// 0x778960
void CGInterface::AddReuseDelayByType(DWORD dwKind, int nTime, const SItemRecord* pItem)
{
    if ( dwKind != REUSE_DELAY_KIND_ITEM )
    {
        m_pItemReuseDelay->AddDelay(dwKind, nTime);
        return;
    }
    if ( !pItem )
        return;
    // An item with a cool-time group delays the whole group (also on the skill side), else itself.
    if ( pItem->byCoolTime )
    {
        m_pItemReuseDelay->AddGroupDelay(pItem->byCoolTime, nTime, nTime);
        m_pSkillCoolTime->AddGroupCooldown(pItem->byCoolTime, nTime, nTime);
    }
    else
    {
        m_pItemReuseDelay->AddItemDelay(pItem->dwID, nTime, nTime);
    }
}

// 0x778F90
void CGInterface::SendMessageType14ForItem(DWORD dwItemId, DWORD dwValue)
{
    const int INTERFACE_MESSAGE_TIMED_JOB = 14;
    if ( SGroupWorldConfig* pConfig = g_GlobalDataManager.FindRecordAt2132(dwItemId) )
        SendMessageByType(INTERFACE_MESSAGE_TIMED_JOB, dwItemId, 1, dwValue, pConfig->dwCoolTime,
                                      1, 0);
}

// 0x7792E0
void CGInterface::SetTimer23(BYTE bOn)
{
    if ( bOn )
        AddTimer(TIMER_23, 1000);
    else
        KillTimer(TIMER_23);
}

// 0x779340
BOOL CGInterface::LoadPendingResource(LPCWSTR pszCodeName)
{
    if ( m_pPendingItemRecord || !wcslen(pszCodeName) )
        return FALSE;
    m_pPendingItemRecord = g_GlobalDataManager.FindItemDataByWideName(pszCodeName)->GetRecord();
    return TRUE;
}

// 0x779390
BOOL CGInterface::SetPendingResource(const SItemRecord* pRecord)
{
    if ( m_pPendingItemRecord || !pRecord )
        return FALSE;
    m_pPendingItemRecord = pRecord;
    return TRUE;
}

// 0x778DC0
void CGInterface::StartTimer11(DWORD dwPeriod)
{
    AddTimer(TIMER_11, dwPeriod);
}

// 0x77E0A0
void CGInterface::ClearPendingActions()
{
    m_listPendingActions.clear();
}

// 0x77E0B0
void CGInterface::ClearQueuedActions()
{
    m_listQueuedActions.clear();
}

// 0x783BC0
void CGInterface::AddPendingAction(int nAction, int nParam)
{
    SGInterfaceValuePair entry;
    entry.nFirst = nAction;
    entry.nSecond = nParam;
    m_listPendingActions.push_back(entry);
}

// 0x783C10
BOOL CGInterface::HasPendingAction(int nAction)
{
    for ( LList<SGInterfaceValuePair>::Type::const_iterator it = m_listPendingActions.begin();
          it != m_listPendingActions.end(); ++it )
    {
        if ( it->nFirst == nAction )
            return TRUE;
    }
    return FALSE;
}

// 0x789380: 0 when the key is taken.
BOOL CGInterface::RegisterOwnedData(DWORD dwKey, void* pData)
{
    if ( m_mapOwnedData.find(dwKey) != m_mapOwnedData.end() )
        return FALSE;
    m_mapOwnedData.insert(LMap<DWORD, void*>::Type::value_type(dwKey, pData));
    return TRUE;
}

// 0x7893F0
void* CGInterface::FindOwnedData(DWORD dwKey)
{
    LMap<DWORD, void*>::Type::iterator it = m_mapOwnedData.find(dwKey);
    if ( it == m_mapOwnedData.end() )
        return NULL;
    return it->second;
}

// 0x789450: free the data block (malloc'ed by its producer) and drop the key.
void CGInterface::RemoveOwnedData(DWORD dwKey)
{
    LMap<DWORD, void*>::Type::iterator it = m_mapOwnedData.find(dwKey);
    if ( it != m_mapOwnedData.end() )
    {
        free(it->second);
        m_mapOwnedData.erase(it);
    }
}

// 0x7891F0
void CGInterface::AddFortressGuild(DWORD dwFortressId, SFortressGuildInfo* pGuild)
{
    if ( m_mapGuilds.find(dwFortressId) != m_mapGuilds.end() )
        return;
    SGuildRecord* pRecord = g_guildManager.AcquireGuild(&pGuild->strGuildName, pGuild->dwGuildId);
    g_guildManager.UpdateGuildEmblems(&pGuild->strGuildName, pGuild->dwGuildId, pGuild->dwCrestRevision,
                                      pGuild->dwUnionId, pGuild->dwUnionCrestRevision);
    m_mapGuilds.insert(LMap<DWORD, SGuildRecord*>::Type::value_type(dwFortressId, pRecord));
    NotifyBoundControls(dwFortressId, pRecord->pGuildEmblem, pRecord->pUnionEmblem);
}

// 0x789290
void CGInterface::RemoveFortressGuild(DWORD dwFortressId)
{
    LMap<DWORD, SGuildRecord*>::Type::iterator it = m_mapGuilds.find(dwFortressId);
    if ( it == m_mapGuilds.end() )
        return;
    g_guildManager.ReleaseGuild(it->second);
    m_mapGuilds.erase(it);
}

// 0x789300
CFTPRuntimeTexture* CGInterface::GetGuildEmblem(int nSide, DWORD dwGuildId)
{
    if ( !dwGuildId )
        return NULL;
    LMap<DWORD, SGuildRecord*>::Type::iterator it = m_mapGuilds.find(dwGuildId);
    if ( it == m_mapGuilds.end() )
        return NULL;
    if ( nSide == 0 )
        return it->second->pGuildEmblem;
    if ( nSide == 1 )
        return it->second->pUnionEmblem;
    return NULL;
}

// 0x7781B0: a line in the system message window (control 68) when its channel nType is enabled;
// notices (6) in light blue, the rest in beige.
void CGInterface::ShowSystemMessageByType(int nType, const wchar_t* pszText)
{
    CIFSystemMessage* pWnd = static_cast<CIFSystemMessage*>(m_windows.FindValueByKey(CONTROL_SYSTEM_MESSAGE, true));
    if ( !pWnd->IsMessageTypeEnabled(nType) )
        return;
    const DWORD dwColor = ( nType == SYSTEM_MESSAGE_NOTICE ) ? COLOR_NOTICE : COLOR_DEFAULT;
    pWnd->AppendFilteredMessage(SYSTEM_MESSAGE_ALPHA, dwColor, pszText, 0, 1);
}

// --- system messages and notices ---

// 0x778190
void CGInterface::ShowSystemMessage(int nType, int nTextId, DWORD dwColor, int nArg4, int nArg5)
{
    if ( CIFSystemMessage* pWnd = static_cast<CIFSystemMessage*>(m_windows.FindValueByKey(CONTROL_SYSTEM_MESSAGE, true)) )
        pWnd->DispatchSystemMessage((char)nType, (WORD)nTextId, dwColor, nArg4, nArg5);
}

// 0x7780C0
int CGInterface::GetLevelDiffTier(BYTE byLevel)
{
    const int nDiff = (int)byLevel - (int)g_pLocalPlayer->m_byLevel;
    if ( nDiff <= -7 )
        return 0;
    if ( nDiff <= -4 )
        return 1;
    if ( nDiff <= 0 )
        return 2;
    return nDiff > 5 ? 4 : 3;
}

// 0x778210: printf-style ShowSystemMessageByType (1024-character buffer).
void __cdecl CGInterface::ShowSystemMessageFormat(int nType, const wchar_t* pszFormat, ...)
{
    wchar_t szText[SYSTEM_MESSAGE_FORMAT_CHARS];
    va_list args;
    va_start(args, pszFormat);
    vswprintf_s(szText, SYSTEM_MESSAGE_FORMAT_CHARS, pszFormat, args);
    va_end(args);
    ShowSystemMessageByType(nType, szText);
}

// 0x778860
void CGInterface::RefreshHudAfterAction()
{
    const int WND_SKILL_WITHDRAWAL_43 = 43;
    const int WND_SKILL_REMOVAL_31    = 31;
    const int SKILL_BOARD_ALL         = 3;

    CIFSkill* pSkillPanel = static_cast<CIFSkill*>(GetMainPopup()->GetSkillWnd());
    if ( pSkillPanel->IsVisible() )
        pSkillPanel->UpdateSkillPoints(SKILL_BOARD_ALL);
    else
        pSkillPanel->SetRefreshPending(1);
    CIFWnd* pWithdrawal = m_windows.FindValueByKey(WND_SKILL_WITHDRAWAL_43, true);
    if ( pWithdrawal && pWithdrawal->IsVisible() )
        static_cast<CIFSkillWithdrawal*>(pWithdrawal)->m_pSkill->RefreshSkills();   // inline 0x7BCE30
    CIFWnd* pRemoval = m_windows.FindValueByKey(WND_SKILL_REMOVAL_31, true);
    if ( pRemoval && pRemoval->IsVisible() && pRemoval->IsKindOf(&g_CIFSkillRemovalBoxRuntimeClass) )
        static_cast<CIFSkillRemovalBox*>(pRemoval)->Refresh();
}

// 0x778AC0
void CGInterface::ReleaseHwanIfFull()
{
    const BYTE HWAN_COUNT_FULL = 5;
    if ( g_pLocalPlayer && g_pLocalPlayer->m_byHwanCount >= HWAN_COUNT_FULL )
        g_InterfaceNetSender.SendHwanRelease(1);
}

// 0x778280
void __cdecl CGInterface::ShowSystemMessageColorFormat(int nAlpha, DWORD dwColor, int nArg5,
                                                       const wchar_t* pszFormat, ...)
{
    wchar_t szText[SYSTEM_MESSAGE_FORMAT_CHARS];
    va_list args;
    va_start(args, pszFormat);
    vswprintf_s(szText, SYSTEM_MESSAGE_FORMAT_CHARS, pszFormat, args);
    va_end(args);
    if ( CIFWnd* pWnd = m_windows.FindValueByKey(CONTROL_SYSTEM_MESSAGE, true) )
        static_cast<CIFSystemMessage*>(pWnd)->AppendFilteredMessage(nAlpha, dwColor, szText, 0, nArg5);
}

// 0x77B580
void CGInterface::ShowNotificationIfNonEmpty(const LWString* pText)
{
    if ( pText->empty() )
        return;
    static_cast<CIFNotify*>(m_windows.FindValueByKey(CONTROL_NOTIFY, true))->ShowNotification(pText);
}

// 0x77B5B0
void CGInterface::ShowNotificationIfNonEmpty42(const LWString* pText)
{
    if ( pText->empty() )
        return;
    static_cast<CIFNotify*>(m_windows.FindValueByKey(CONTROL_NOTIFY_42, true))->ShowNotification(pText);
}

// 0x77B6A0. The cursor ray runs from the near to the far point of the screen position; its hit
// region lands in pTo's region (pTo's cell fields are the caller's). The move check is the region
// manager's slot 12 with the caller's places (out-of-mesh bit only).
BOOL CGInterface::PickWorldPosition(const MSG* pMsg, const NavPlace* pFrom, float* pfDistanceSq, NavPlace* pTo)
{
    const DWORD MOVE_OUT_OF_MESH = 0x10000000;

    D3DXVECTOR3 vNear;
    D3DXVECTOR3 vFar;
    ScreenToWorldRay(pMsg->pt.x, pMsg->pt.y, &vNear.x, &vFar.x);
    const D3DXVECTOR3 vDirection = vFar - vNear;

    WORD        wHitRegion;
    D3DXVECTOR3 vHit;
    if ( !g_World.IntersectWorldSegment(pFrom, vNear, vDirection, &wHitRegion, &vHit) )
        return FALSE;
    pTo->x = vHit.x;
    pTo->y = vHit.y;
    pTo->z = vHit.z;
    pTo->wRegionID = wHitRegion;

    if ( g_pRegionManager->ResolveMove(1, 1, const_cast<NavPlace*>(pFrom), pTo, NULL, NULL) & MOVE_OUT_OF_MESH )
        return FALSE;
    *pfDistanceSq = ComputeRegionDistanceSquared(&pFrom->wRegionID, &pFrom->x, &pTo->wRegionID, &pTo->x, NULL);
    return TRUE;
}

// 0x778AE0: the count goes into the local player; the gauge animates when forced, else a nonzero
// count shows it still and 0 leaves the window alone.
void CGInterface::SetAutoFlagNotifyWnd11(BYTE byHwanCount, int bForce)
{
    g_pLocalPlayer->m_byHwanCount = byHwanCount;
    BYTE bAnimate;
    if ( bForce )
        bAnimate = 1;
    else if ( byHwanCount )
        bAnimate = 0;
    else
        return;
    static_cast<CIFPlayerMiniInfo*>(m_windows.FindValueByKey(CONTROL_PLAYER_MINI_INFO, true))->SetHwanAnimation(bAnimate);
}

// --- timers, cursor, camera tween ---

// 0x778DA0
void CGInterface::StopTimer22()
{
    m_dwCountdownValue = 0;
    KillTimer(TIMER_22);
}

// 0x777EC0
void CGInterface::SetBaseValue(int nValue)
{
    if ( m_nCursorOverride == -1 && m_nDefaultCursor != nValue )
        g_pControler->SetCursorResource(nValue);
    m_nDefaultCursor = nValue;
}

// 0x777F20. The kinds pass on: 3 every argument; 4..10 and 13 the id and the remaining time
// (not paused, category 0); 11 only bAdd; 12 the id; 14 also dwParam. Any other kind only
// re-lays the icons.
void CGInterface::SendMessageByType(BYTE byKind, DWORD dwId, BYTE bAdd, DWORD dwRemaining, DWORD dwParam,
                                    BYTE bPaused, BYTE byCategory)
{
    CIFMagicStateBoard* pBoard = static_cast<CIFMagicStateBoard*>(m_windows.FindValueByKey(WND_MAGIC_STATE_22, true));
    switch ( byKind )
    {
    case 3:
        pBoard->UpdateSpecialState(byKind, dwId, bAdd, dwRemaining, dwParam, bPaused, byCategory);
        break;
    case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 13:
        pBoard->UpdateSpecialState(byKind, dwId, bAdd, dwRemaining, 0, 1, 0);
        break;
    case 11:
        pBoard->UpdateSpecialState(byKind, 0, bAdd, 0, 0, 1, 0);
        break;
    case 12:
        pBoard->UpdateSpecialState(byKind, dwId, bAdd, 0, 0, 1, 0);
        break;
    case 14:
        pBoard->UpdateSpecialState(byKind, dwId, bAdd, dwRemaining, dwParam, 1, 0);
        break;
    }
    static_cast<CIFMagicStateBoard*>(m_windows.FindValueByKey(WND_MAGIC_STATE_22, true))->LayoutStateIcons();
}

// 0x78DB50: restart timers 4 and 5 with the new periods; the tween progress starts at 0.
void CGInterface::StartCameraTween(int nKind, int nRange, int nTimer4Period, int nTimer5Period)
{
    m_adwTimerState[0] = nKind;
    m_adwTimerState[1] = nTimer4Period;
    m_dw420 = nRange;
    m_adwTimerState[3] = nRange;
    m_adwTimerState[2] = nTimer5Period;
    if ( HasTimer(TIMER_CAMERA_TWEEN_A) )
        KillTimer(TIMER_CAMERA_TWEEN_A);
    if ( HasTimer(TIMER_CAMERA_TWEEN_B) )
        KillTimer(TIMER_CAMERA_TWEEN_B);
    m_f418 = 0.0f;
    m_f41C = 0.0f;
    AddTimer(TIMER_CAMERA_TWEEN_A, m_adwTimerState[1]);
    AddTimer(TIMER_CAMERA_TWEEN_B, m_adwTimerState[2]);
    m_by424 = 1;
}

// --- option file ---

// 0x77C190: only the hotkey table and the option byte are kept; the other option sets are read into
// defaults and dropped.
BOOL CGInterface::LoadControlSettings()
{
    SDisplaySettings displaySettings;
    SGameOptions gameOptions;
    SAudioOptions audioOptions;
    audioOptions.anVolume[SAudioOptions::CHANNEL_MUSIC] = 30;
    audioOptions.anVolume[SAudioOptions::CHANNEL_EFFECT] = 50;
    audioOptions.anVolume[SAudioOptions::CHANNEL_ENVIRONMENT] = 50;
    audioOptions.abMute[SAudioOptions::CHANNEL_MUSIC] = 0;
    audioOptions.abMute[SAudioOptions::CHANNEL_EFFECT] = 0;
    audioOptions.abMute[SAudioOptions::CHANNEL_ENVIRONMENT] = 0;
    BYTE byOptionFlag = 0;

    char szPath[512];
    StringCchPrintfA(szPath, sizeof(szPath), "%s\\Setting\\%s", g_pMainFrame->m_szProgramDir, "SROptionSet.dat");
    if ( !LoadClientOptions(szPath, &displaySettings, &audioOptions, &gameOptions, m_adwPrimaryKeyBinding,
                            &byOptionFlag) )
        return FALSE;
    WriteInterfaceOptionByte((char)byOptionFlag);
    return TRUE;
}

// --- window helpers ---

// 0x798CF0
CIFQuickPartyWnd* CGInterface::GetQuickPartyWnd()
{
    return static_cast<CIFQuickPartyWnd*>(m_windows.FindValueByKey(CONTROL_QUICK_PARTY, true));
}

// 0x798D00
CIFMainPopup* CGInterface::GetMainPopup()
{
    // The CIFMainPopup registered as control 25.
    return static_cast<CIFMainPopup*>(m_windows.FindValueByKey(CONTROL_MAIN_POPUP, true));
}

// 0x7994E0
CNIFUnderMenuBar* CGInterface::GetUnderMenuBar()
{
    // The CNIFUnderMenuBar registered as NIF interface 175.
    return static_cast<CNIFUnderMenuBar*>(g_NInterfaceResource.GetInterface(NIF_UNDER_MENU_BAR));
}

// 0x799A10
CNIFFreeBattlePvp* CGInterface::GetFrPvpWnd()
{
    // The free-PVP window registered as NIF interface 187.
    return static_cast<CNIFFreeBattlePvp*>(g_NInterfaceResource.GetInterface(NIF_FR_PVP));
}

// 0x7994F0: the tab window of the community window (no NULL test, as the original).
CGWnd* CGInterface::GetCommunityTabWnd()
{
    return static_cast<CNIFGuildWnd*>(g_NInterfaceResource.GetInterface(NIF_COMMUNITY))->m_pCommunityView;
}

// 0x798B70
void CGInterface::CenterWndOnScreen(CGWnd* pWnd, int nUnused)
{
    const SDisplayConfig* pDisplay = GetCurrentDisplayConfig();
    const int nCenterX = pDisplay->nScreenWidth / 2;
    const int nCenterY = pDisplay->nScreenHeight / 2;
    RECT rc;
    pWnd->GetRect(&rc);   // {x, y, cx, cy}
    static_cast<CIFWnd*>(pWnd)->MoveToAlias(nCenterX - rc.right / 2, nCenterY - rc.bottom / 2);   // slot 39
}

// 0x798FE0
void CGInterface::ToggleLetterAlarmIcon(BYTE bOn)
{
    CGWnd* pManager = GetAlarmGuideManager();
    if ( bOn )
        static_cast<CAlramGuideMgrWnd*>(pManager)->GetOrCreateGuideWindow(GUIDE_LETTER_ALARM);
    else
        static_cast<CAlramGuideMgrWnd*>(pManager)->RemoveGuideWindow(GUIDE_LETTER_ALARM);
}

// 0x799440 (inline in most callers): the beginner guide icon (30006) on the alarm guide manager.
void CGInterface::ShowBeginnerGuideIcon()
{
    static_cast<CAlramGuideMgrWnd*>(GetAlarmGuideManager())->GetOrCreateGuideWindow(GUIDE_BEGINNER);
}

// 0x799460
void CGInterface::ToggleAchievementGuideIcon(BYTE bOn)
{
    CGWnd* pManager = m_windows.FindValueByKey(CONTROL_ALARM_GUIDE, true);
    if ( bOn )
        static_cast<CAlramGuideMgrWnd*>(pManager)->GetOrCreateGuideWindow(GUIDE_ACHIEVEMENT);
    else
        static_cast<CAlramGuideMgrWnd*>(pManager)->RemoveGuideWindow(GUIDE_ACHIEVEMENT);
}

// 0x799B90
void CGInterface::ToggleModeGuideIcon(BYTE bOn)
{
    CGWnd* pManager = GetAlarmGuideManager();
    if ( bOn )
        static_cast<CAlramGuideMgrWnd*>(pManager)->GetOrCreateGuideWindow(GUIDE_MODE_TOGGLE);
    else
        static_cast<CAlramGuideMgrWnd*>(pManager)->RemoveGuideWindow(GUIDE_MODE_TOGGLE);
}

// 0x799C00
void CGInterface::ShowOpenMarketIcon(BYTE bOn)
{
    CGWnd* pManager = GetAlarmGuideManager();
    if ( bOn )
        static_cast<CAlramGuideMgrWnd*>(pManager)->GetOrCreateGuideWindow(GUIDE_OPEN_MARKET);
    else
        static_cast<CAlramGuideMgrWnd*>(pManager)->RemoveGuideWindow(GUIDE_OPEN_MARKET);
}

// 0x799C30
void CGInterface::ToggleOpenMarketResources(BYTE bOpen)
{
    CNIFWnd* pWnd = g_NInterfaceResource.GetInterface(NIF_OPEN_MARKET);   // inlined 0x7999A0
    if ( bOpen )
    {
        if ( !pWnd )
            g_NInterfaceResource.LoadInterfaceFile("res_ui\\open_market_2.2dt", this, false);
    }
    else if ( pWnd )
    {
        g_NInterfaceResource.RemoveInterface(NIF_OPEN_MARKET);
    }
}

// 0x799CC0
void CGInterface::ToggleFrPvpWnd(BYTE bOpen)
{
    CNIFWnd* pWnd = g_NInterfaceResource.GetInterface(NIF_FR_PVP);
    if ( bOpen )
    {
        if ( !pWnd )
            g_NInterfaceResource.LoadInterfaceFile("res_ui\\frpvp.2dt", this, false);
        if ( g_NInterfaceResource.GetInterface(NIF_FR_PVP) )
            PositionFrPvpWnd();
    }
    else if ( pWnd )
    {
        g_NInterfaceResource.RemoveInterface(NIF_FR_PVP);
    }
}

// 0x799A20
void CGInterface::PositionFrPvpWnd()
{
    if ( !g_NInterfaceResource.GetInterface(NIF_FR_PVP) )
        return;
    const int x = GetCurrentDisplayConfig()->nScreenWidth - FR_PVP_RIGHT_MARGIN;
    if ( CNIFWnd* pWnd = g_NInterfaceResource.GetInterface(NIF_FR_PVP) )
        pWnd->MoveTo(x, FR_PVP_TOP);   // slot 38
}

// 0x79E5E0
void CGInterface::FocusServerEventWnd()
{
    if ( !g_NInterfaceResource.GetInterface(NIF_SERVER_EVENT) )   // inlined 0x799490
        return;
    g_NInterfaceResource.GetInterface(NIF_SERVER_EVENT)->ToggleVisible();
    OnWndToggled(g_NInterfaceResource.GetInterface(NIF_SERVER_EVENT));   // the twin 0x79AB80
}

// 0x79A7E0
void CGInterface::OnWndToggled(CGWnd* pWnd)
{
    if ( !IsVisible() )
        return;
    if ( pWnd->IsVisible() )
    {
        pWnd->RequestTailReorder();   // slot 20
        RaiseOverlayWindows();
        g_pSoundBody->PlayUiSound(L"snd_window_open");
    }
    else
    {
        g_pSoundBody->PlayUiSound(L"snd_window_close");
    }
}

// --- the open-market windows ---

// 0x7795E0
void CGInterface::DestroyWindow520()
{
    if ( m_pOpenMarket )
    {
        m_pOpenMarket->~CNIFWnd();   // slot 2, flags 1: then MemCacheFree
        MemCacheFree(m_pOpenMarket);
        m_pOpenMarket = NULL;
    }
}

// 0x779610
void CGInterface::DestroyWindow521()
{
    if ( m_pOpenMarketRegister )
    {
        m_pOpenMarketRegister->~CNIFWnd();
        MemCacheFree(m_pOpenMarketRegister);
        m_pOpenMarketRegister = NULL;
    }
}

// 0x779640
void CGInterface::DestroyWindow522()
{
    if ( m_pOpenMarketBalance )
    {
        m_pOpenMarketBalance->~CNIFWnd();
        MemCacheFree(m_pOpenMarketBalance);
        m_pOpenMarketBalance = NULL;
    }
}

// --- small state members ---

// 0x777A00
void CGInterface::HideWnd161()
{
    m_pWnd161->SetVisible(0);
}

// 0x778C40
void CGInterface::SetActionFlag(BYTE bOn)
{
    if ( bOn )
        m_dw4F4 = GetTickCount();
    m_by4F8 = bOn;
}

// 0x778C70
void CGInterface::AddQuest(const SQuestInfo* pInfo)
{
    g_pLocalPlayer->GetQuestManager()->AddQuest(pInfo);
    if ( g_NInterfaceResource.GetInterface(NIF_QUEST_LIST) )
        static_cast<CNIFQuest*>(g_NInterfaceResource.GetInterface(NIF_QUEST_LIST))->RefreshQuestList();
}

// 0x778CB0
void CGInterface::RefreshQuest(const SQuestInfo* pQuest)
{
    if ( g_NInterfaceResource.GetInterface(NIF_QUEST_LIST) )
        static_cast<CNIFQuest*>(g_NInterfaceResource.GetInterface(NIF_QUEST_LIST))->RefreshQuestList();
    if ( g_NInterfaceResource.GetInterface(NIF_MINI_QUEST) )
        static_cast<CNIFMiniQuestWnd*>(g_NInterfaceResource.GetInterface(NIF_MINI_QUEST))->RefreshQuest(pQuest->m_questId);
}

// 0x778D10
void CGInterface::RemoveQuest(DWORD dwQuestId)
{
    g_pLocalPlayer->GetQuestManager()->RemoveQuestEntry(dwQuestId);
    if ( g_NInterfaceResource.GetInterface(NIF_QUEST_LIST) )
        static_cast<CNIFQuest*>(g_NInterfaceResource.GetInterface(NIF_QUEST_LIST))->RefreshQuestList();
    if ( g_NInterfaceResource.GetInterface(NIF_MINI_QUEST) )
        static_cast<CNIFMiniQuestWnd*>(g_NInterfaceResource.GetInterface(NIF_MINI_QUEST))->RemoveActiveQuest(dwQuestId);
    if ( dwQuestId == CNIFQuest::s_dwSelectedQuestId )
        CNIFQuest::s_dwSelectedQuestId = 0;
}

// 0x778E50
void CGInterface::SetValues4AC(DWORD dwA, DWORD dwB, DWORD dwC)
{
    m_dw4AC = dwA;
    m_dw4B0 = dwB;
    m_dw4B4 = dwC;
}

// 0x778EF0
LList<SGInterfaceTextRowA>::Type* CGInterface::GetTextRowListA(BYTE byList)
{
    if ( byList < 1 || byList > TEXT_ROW_LIST_COUNT )
        return NULL;
    return &m_alistTextA[byList - 1];
}

// 0x778F20
LList<SGInterfaceTextRowB>::Type* CGInterface::GetTextRowListB(BYTE byList)
{
    if ( byList < 1 || byList > TEXT_ROW_LIST_COUNT )
        return NULL;
    return &m_alistTextB[byList - 1];
}

// 0x779680
void CGInterface::RestartTimer(BYTE byTimerId, BYTE byPeriod)
{
    KillTimer(byTimerId);
    m_nCapeBlinkTicks = 1000 * byPeriod;
    // BUG(CL-1912): the timer runs with byPeriod milliseconds, not the byPeriod seconds kept at +0x708.
    AddTimer(byTimerId, byPeriod);
}

// 0x778650: select pTarget (NULL: clear the selection id only). The marker decal follows the target
// with a texture by its kind; a selected COS of the local player also becomes the COS panel's
// active entry.
void CGInterface::SetSelectedTarget(CIGIDObject* pTarget)
{
    if (!pTarget)
    {
        m_dwSelectedObjectId = 0;
        return;
    }

    DWORD dwGID = pTarget->m_dwGID;
    // (the original looks dwGID up with CIGIDObject::GetGidObject 0x9C3220 and drops the result)
    if (!pTarget->IsKindOf(&g_CIItemRuntimeClass) && m_dwSelectedObjectId != pTarget->m_dwGID)
        m_dwPrevSelectedObjectId = m_dwSelectedObjectId;
    m_dwSelectedObjectId = pTarget->m_dwGID;
    m_pSelectionDecal->Show(TRUE);

    if (pTarget->IsKindOf(&g_CICMonsterRuntimeClass) || pTarget->IsKindOf(&g_CICCosRuntimeClass))
        m_pSelectionDecal->SetTextureIndex(DECAL_SLOT_MONSTER);
    else if (pTarget->IsKindOf(&g_CICUserRuntimeClass))
        m_pSelectionDecal->SetTextureIndex(DECAL_SLOT_USER);
    else
        m_pSelectionDecal->SetTextureIndex(DECAL_SLOT_OBJECT);
    m_pSelectionDecal->SetTrackedObject(dwGID);
    m_pSelectionDecal->Show(TRUE);

    CCOSDataMgr* pCosData = g_pLocalPlayer->GetCosDataMgr();
    if (!pCosData->FindCos(dwGID))
        return;
    CIFWnd* pCosPanel = m_windows.FindValueByKey(CONTROL_COS_MANAGER, true);   // 0x799360 inlined
    if (pCosData->FindCos(dwGID)->byType == COS_TYPE_4)                        // 0x99DDB0 inlined
        static_cast<CIFCOSManager*>(pCosPanel)->SetActiveCOS(pCosData->m_dwField14);
    else
        static_cast<CIFCOSManager*>(pCosPanel)->SetActiveCOS(dwGID);
}

// 0x777E70
void CGInterface::SetCursor(int nCursor)
{
    if (nCursor == -1)
    {
        g_pControler->SetCursorResource(m_nDefaultCursor);
        g_bClickToDrag = 1;
    }
    else
    {
        g_pControler->SetCursorResource(nCursor);
        g_bClickToDrag = 0;
    }
    m_nCursorOverride = nCursor;
}

// 0x777B50
void CGInterface::UpdateCachedIndex()
{
    CIFWnd* pEquipment = GetMainPopup()->GetEquipment();
    m_dw61C = CACHED_INDEX_EMPTY - (static_cast<CIFEquipment*>(pEquipment)->GetEquipSlotObject(EQUIP_SLOT_6)->IsValid() != 0);
}

// 0x777C30
void CGInterface::PrintChat(int nAlpha, const wchar_t* pszText, DWORD dwColor, int nArg)
{
    static_cast<CIFChatViewer*>(m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true))
        ->AppendChatMessage(nAlpha, dwColor, pszText, 0, nArg);
}

// 0x777C60
void CGInterface::PrintFormattedChat(int nAlpha, DWORD dwColor, int nArg, const wchar_t* pszFormat, ...)
{
    wchar_t szText[CHAT_FORMAT_CHARS];
    va_list args;
    va_start(args, pszFormat);
    vswprintf_s(szText, CHAT_FORMAT_CHARS, pszFormat, args);
    va_end(args);
    static_cast<CIFChatViewer*>(m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true))
        ->AppendChatMessage(nAlpha, dwColor, szText, 0, nArg);
}

// 0x78BB50
bool CGInterface::LoadCommandDefinitions()
{
    IFileManager* pFM = g_Game.m_pMediaFM;   // 0x4F9C70
    HANDLE hFile = pFM->Open("config\\command.txt", GENERIC_READ, 0);    // slot 11
    if (hFile == INVALID_HANDLE_VALUE)
        return false;

    DWORD dwSize = pFM->GetFileSize(hFile, NULL);                         // slot 35
    // operator new maps to the CRT malloc in this build, so both buffers are released with free().
    char* pszAnsi = (char*)::operator new(dwSize + 1);
    pszAnsi[dwSize] = 0;
    DWORD dwRead = 0;
    pFM->Read(hFile, pszAnsi, dwSize, &dwRead);                           // slot 18
    pFM->Close(hFile);                                                    // slot 17

    int nChars = MultiByteToWideChar(CP_ACP, 0, pszAnsi, -1, NULL, 0);
    wchar_t* pszText = (wchar_t*)::operator new(2 * (nChars + 1));
    MultiByteToWideChar(CP_ACP, 0, pszAnsi, -1, pszText, nChars);
    pszText[nChars] = 0;
    free(pszAnsi);

    CStringLineReaderW reader(TRUE, TRUE);
    reader.Attach(pszText, nChars);
    STRING_SEPARATORS_W separators;
    separators.Add(L'"', 0);
    separators.Add(L' ', 0);
    LWString strName;
    while (CStringProcessW* pLine = reader.NextNonEmptyLine())
    {
        int nId = pLine->ReadInt(NULL, true);
        pLine->SkipTo(L'"', true);
        pLine->ReadToken(&strName, &separators, true, false);
        pLine->SkipTo(L'"', true);
        if (m_hashCommandIds.find(strName) != m_hashCommandIds.end()
            && !BSAssertDialog(DUPLICATE_COMMAND_LINE, s_szSourceFile, s_szDuplicateCommand, nId, strName.c_str()))
        {
            __debugbreak();
        }
        m_hashCommandIds[strName] = (DWORD)nId;
    }
    free(pszText);
    return true;
}

// 0x78BEA0. The command is the first token of the line, its leading '/' included (config\command.txt
// names start with it); only the second token is handed back as an argument.
int CGInterface::ResolveSlashCommand(const wchar_t* pszLine, int* pnUnused, LVector<LWString>::Type* pArgs)
{
    if ( pszLine[0] != L'/' )
        return -1;

    CStringProcessW line;
    line.Attach(const_cast<wchar_t*>(pszLine));
    STRING_SEPARATORS_W separators;
    separators.AddSeparator(L'\t').AddSeparator(L'\r').AddSeparator(L' ');

    LWString strToken;
    if ( !line.ReadToken(&strToken, &separators, true, false) )
        return -1;
    LHashMap<LWString, DWORD>::Type::iterator it = m_hashCommandIds.find(strToken);
    if ( it == m_hashCommandIds.end() )
        return -1;
    if ( line.ReadToken(&strToken, &separators, true, false) && !strToken.empty() )
        pArgs->push_back(strToken);
    return (int)it->second;
}

// 0x77BA50
BYTE* CGInterface::GetFatigueThresholds()
{
    static BYTE s_abyHours[2] = { 0, 0 };
    return s_abyHours;
}

// 0x77CB80
void CGInterface::PlayEventMusic(int nMode, const LString* pstrFile)
{
    const UINT EVENT_MUSIC_PRIORITY = 1;
    static int s_nPlaying = -1;      // 0x00EBE348
    if ( s_nPlaying == nMode )
        return;
    if ( nMode == 1 )
    {
        if ( pstrFile )
            g_pSoundBody->SetMusicPriority(pstrFile->c_str(), EVENT_MUSIC_PRIORITY, 1);
        else
            g_pSoundBody->ClearMusicPriority(FALSE, EVENT_MUSIC_PRIORITY);
        s_nPlaying = 1;
    }
    else
    {
        g_pSoundBody->ClearMusicPriority(FALSE, s_nPlaying);
        s_nPlaying = -1;
    }
}

// 0x79A200
void CGInterface::ForgetHiddenWindow(DWORD dwWindowId)
{
    for ( LVector<DWORD>::Type::iterator it = s_vecHiddenWindows.begin(); it != s_vecHiddenWindows.end(); ++it )
    {
        if ( *it == dwWindowId )
            *it = 0;
    }
}

// 0x79A620
void CGInterface::RaiseOverlayWindows()
{
    m_windows.FindValueByKey(WND_SYSTEM_MENU, true)->RequestTailReorder();
    if (m_windows.FindValueByKey(WND_SYSTEM_MENU, true)->IsVisible())
    {
        CIFWnd* pWnd32 = m_windows.FindValueByKey(CONTROL_OVERLAY_32, true);
        if (pWnd32 && pWnd32->IsVisible())
            pWnd32->RequestTailReorder();
    }
    m_windows.FindValueByKey(CONTROL_OVERLAY_97, true)->RequestTailReorder();
    m_windows.FindValueByKey(CONTROL_OVERLAY_20, true)->RequestTailReorder();
    m_windows.FindValueByKey(CONTROL_NOTIFY, true)->RequestTailReorder();
    m_windows.FindValueByKey(CONTROL_NOTIFY_42, true)->RequestTailReorder();

    LVector<int>::Type vecIds;
    CollectChildControlIds(&vecIds);
    for (LVector<int>::Type::iterator it = vecIds.begin(); it != vecIds.end(); ++it)
    {
        CGWnd* pChild = GetChildById(*it);
        if (pChild && pChild->IsKindOf(&g_CIFMessageBoxRuntimeClass))
            pChild->RequestTailReorder();
    }
}

// 0x78C910 (slot 10): build the in-game interface from resinfo\ginterface.txt. nParam 0: a fresh
// login (the default camera is set); 2: a teleport (the warp sound plays).
char CGInterface::OnCreate(int nParam)
{
    if (!g_Game.m_settings.dwLanguage)
    {
        HIMC hImc = ImmGetContext(g_pMainFrame->GetHWnd());
        ImmSetConversionStatus(hImc, IME_CMODE_NATIVE, 0);
        ImmReleaseContext(g_pMainFrame->GetHWnd(), hImc);
    }
    SetVisible(0);
    LoadCommandDefinitions();
    if (!nParam)
        g_charDependentData.SetDefaultCameraParameters();

    m_fCameraDistance = g_pMainFrame->m_Camera.fDistance;
    m_fCameraZoom     = m_fCameraDistance;
    g_pCamera->GetResolution();   // result unused (as in the original)

    m_windows.SetResourceNameAndHash("resinfo\\ginterface.txt");
    m_windows.CreateControlsFromLayout(LString("Create"), this);
    LoadWindowPositions();

    // The 1600x1200 black fade window over the game process.
    RECT rcRoot = { 0, 0, ROOT_WIDTH, ROOT_HEIGHT };
    m_pRootWnd = CGWnd::CreateWnd(g_pGameProcess, &g_CIFFadeRuntimeClass, &rcRoot,
                                  ROOT_CONTROL_ID, 0);
    static_cast<CIFFade*>(m_pRootWnd)->m_dwColor = ROOT_FADE_COLOR;
    m_pRootWnd->SetVisible(0);

    m_windows.FindValueByKey(CONTROL_PLAYER_MINI_INFO, true);   // results unused
    m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true);
    m_pMainPopupWnd = m_windows.FindValueByKey(CONTROL_MAIN_POPUP, true);
    m_pWnd30        = m_windows.FindValueByKey(WND_NPC, true);
    if (!m_pMainPopupWnd && !BSAssertDialog(MAIN_POPUP_ASSERT_LINE, s_szSourceFile, "Main Popup Window is not made"))
        __debugbreak();
    m_pMainPopupWnd->SetVisible(0);
    m_pMessageBox = m_windows.FindValueByKey(CONTROL_MESSAGE_BOX, true);
    m_pMessageBox->SetVisible(0);

    m_windows.FindValueByKey(CONTROL_PLAYER_MINI_INFO, true)->SetVisible(1);
    m_windows.FindValueByKey(CONTROL_WINDOW_16, true)->SetVisible(1);
    m_windows.FindValueByKey(WND_SYSTEM_MENU, true)->SetVisible(0);
    m_windows.FindValueByKey(CONTROL_WINDOW_23, true)->SetVisible(0);
    m_windows.FindValueByKey(WND_EXCHANGE, true)->SetVisible(0);

    CIFMainPopup* pMainPopup = static_cast<CIFMainPopup*>(m_pMainPopupWnd);
    CIFWnd* pWnd15 = m_windows.FindValueByKey(WND_NPC_STORE, true);
    pMainPopup->GetInventory()->m_pNpcStoreWnd = pWnd15;
    CIFWnd* pWnd19 = m_windows.FindValueByKey(CONTROL_WINDOW_19, true);
    pMainPopup->GetInventory()->m_pStorageRoom = pWnd19;

    m_windows.FindValueByKey(CONTROL_WINDOW_99, true)->SetAlpha(0xFF);   // CTextBoard slot 9
    m_windows.FindValueByKey(CONTROL_WINDOW_99, true)->SetVisible(0);

    // The three notice lines: positions, frames and text colours.
    static_cast<CIFNotify*>(m_windows.FindValueByKey(CONTROL_OVERLAY_20, true))->SetVerticalPosition(NOTIFY_20_Y);
    static_cast<CIFNotify*>(m_windows.FindValueByKey(CONTROL_OVERLAY_20, true))->SetTextColor(128, 45, 67);
    static_cast<CIFNotify*>(m_windows.FindValueByKey(CONTROL_NOTIFY, true))->SetVerticalPosition(NOTIFY_35_Y);
    static_cast<CIFStretchWnd*>(m_windows.FindValueByKey(CONTROL_NOTIFY, true))->LoadEdgeTextures(
        LString("interface\\ifcommon\\com_warning_edge2.ddj"), LString("interface\\ifcommon\\com_warning_edge.ddj"),
        LString("interface\\ifcommon\\com_warning_edge2.ddj"), LString("interface\\ifcommon\\com_warning_edge.ddj"));
    static_cast<CIFStretchWnd*>(m_windows.FindValueByKey(CONTROL_NOTIFY, true))->LoadSharedCornerTexture(
        LString("interface\\ifcommon\\com_warning_corner.ddj"));
    static_cast<CIFNotify*>(m_windows.FindValueByKey(CONTROL_NOTIFY, true))->SetTextColor(0, 52, 92);
    static_cast<CIFNotify*>(m_windows.FindValueByKey(CONTROL_NOTIFY_42, true))->SetVerticalPosition(NOTIFY_42_Y);
    static_cast<CIFStretchWnd*>(m_windows.FindValueByKey(CONTROL_NOTIFY_42, true))->LoadEdgeTextures(
        LString("interface\\ifcommon\\com_quest_edge2.ddj"), LString("interface\\ifcommon\\com_quest_edge.ddj"),
        LString("interface\\ifcommon\\com_quest_edge2.ddj"), LString("interface\\ifcommon\\com_quest_edge.ddj"));
    static_cast<CIFStretchWnd*>(m_windows.FindValueByKey(CONTROL_NOTIFY_42, true))->LoadSharedCornerTexture(
        LString("interface\\ifcommon\\com_quest_corner.ddj"));
    static_cast<CIFNotify*>(m_windows.FindValueByKey(CONTROL_NOTIFY_42, true))->SetTextColor(0, 91, 66);

    m_pWnd161 = m_windows.FindValueByKey(CONTROL_WINDOW_161, true);
    m_pWnd161->SetVisible(0);
    m_pWnd410 = m_windows.FindValueByKey(CONTROL_WINDOW_410, true);
    m_pWnd410->SetVisible(0);
    m_pQuickStateWnd = m_windows.FindValueByKey(CONTROL_QUICK_STATE, true);
    m_pQuickStateWnd->m_byPhaseGate = 0;       // inline setter 0xB9DAD0
    m_pQuickStateHalfWnd = m_windows.FindValueByKey(CONTROL_QUICK_STATE_HALF, true);
    m_pQuickStateHalfWnd->m_byPhaseGate = 0;
    m_pHelperBubble = static_cast<CIFHelperBubbleWindow*>(m_windows.FindValueByKey(CONTROL_OVERLAY_97, true));
    m_pHelperBubble->SetVisible(0);
    m_pWnd103 = m_windows.FindValueByKey(CONTROL_WINDOW_103, true);
    m_pWnd103->SetVisible(0);

    UpdateCachedIndex();
    if (nParam == CREATE_AFTER_TELEPORT)
        g_pSoundBody->PlayUiSound(L"snd_warp");
    m_wPlaySeconds = 0;
    ArrangeWindows();

    // The start-up text through a %s format (the original passes it as the format string).
    PrintFormattedChat(0xFF, STARTING_MSG_COLOR, 1, L"%s", g_TextStringManager.GetText(L"UIIT_STT_STARTING_MSG")->c_str());
    SetCursor(-1);
    SetVisible(0);
    RefreshCameraAndWorldMap(1, 1);
    FindWindowsAtPoint(g_pControler->m_nMouseX, g_pControler->m_nMouseY, &m_listHoverWindows);
    SetExtentAlias(GetCurrentDisplayConfig()->nScreenWidth, GetCurrentDisplayConfig()->nScreenHeight);

    m_afCameraTarget[0] = g_pMainFrame->m_Camera.vLookAt.x;
    m_afCameraTarget[1] = g_pMainFrame->m_Camera.vLookAt.y;
    m_afCameraTarget[2] = g_pMainFrame->m_Camera.vLookAt.z;
    m_dwSubstituteRefObjId = g_Game.GetEventRefObjId(0);
    m_pCameraSlid = new CCameraSlid();
    m_pCameraSlid->m_pCamera = &g_pMainFrame->m_Camera;
    static_cast<CIFRegionView*>(m_windows.FindValueByKey(CONTROL_WINDOW_83, true))->m_pGame = static_cast<CGame*>(g_pMainFrame);
    return 1;
}

// 0x79A840
void CGInterface::SaveWndPosition(DWORD nControlId, int x, int y)
{
    POINT pt;
    pt.x = x;
    pt.y = y;
    m_mapWndPositions[nControlId] = pt;
}

// 0x79EB20
void CGInterface::LoadWindowPositions()
{
    char szPath[512];
    sprintf_s(szPath, sizeof(szPath), "%s\\Setting\\wndpos.dat", g_pMainFrame->m_szProgramDir);
    FILE* pFile = NULL;
    fopen_s(&pFile, szPath, "rb+");
    if (!pFile)
        return;

    DWORD dwVersion = 0;
    DWORD dwReserved = 0;
    int nWidth = 0;
    int nHeight = 0;
    fread(&dwVersion, sizeof(dwVersion), 1, pFile);
    if (dwVersion == WNDPOS_FILE_VERSION)
    {
        fread(&dwReserved, sizeof(dwReserved), 1, pFile);
        fread(&nWidth, sizeof(nWidth), 1, pFile);
        fread(&nHeight, sizeof(nHeight), 1, pFile);
    }
    if (dwVersion != WNDPOS_FILE_VERSION
        || nWidth != GetCurrentDisplayConfig()->nScreenWidth
        || nHeight != GetCurrentDisplayConfig()->nScreenHeight)
    {
        fclose(pFile);
        SaveWindowPositions();
        return;
    }

    for (int i = 0; i < _countof(s_anSavedWndIds); ++i)
    {
        int x = 0;
        int y = 0;
        fread(&x, sizeof(x), 1, pFile);
        fread(&y, sizeof(y), 1, pFile);
        if (CIFWnd* pWnd = m_windows.FindValueByKey(s_anSavedWndIds[i], true))
            pWnd->MoveTo(x, y);
        SaveWndPosition(s_anSavedWndIds[i], x, y);
    }
    fclose(pFile);
}

// --- queued actions ---

// 0x783B70
void CGInterface::AddQueuedAction(int nAction, int nParam)
{
    SGInterfaceValuePair entry;
    entry.nFirst = nAction;
    entry.nSecond = nParam;
    m_listQueuedActions.push_back(entry);
}

// 0x783CB0: every entry of nAction takes nParam.
void CGInterface::UpdateQueuedAction(int nAction, int nParam)
{
    for ( LList<SGInterfaceValuePair>::Type::iterator it = m_listQueuedActions.begin();
          it != m_listQueuedActions.end(); ++it )
    {
        if ( it->nFirst == nAction )
            it->nSecond = nParam;
    }
}

// 0x784F70: the first entry of nAction only.
void CGInterface::RemoveQueuedAction(int nAction)
{
    for ( LList<SGInterfaceValuePair>::Type::iterator it = m_listQueuedActions.begin();
          it != m_listQueuedActions.end(); ++it )
    {
        if ( it->nFirst == nAction )
        {
            m_listQueuedActions.erase(it);
            return;
        }
    }
}

// --- transient items ---

// 0x783D00
CSOItem* CGInterface::GetTransientItem(BYTE byIndex)
{
    int nIndex = 0;
    for ( LList<CSOItem*>::Type::iterator it = m_listTransientItems.begin();
          it != m_listTransientItems.end(); ++it, ++nIndex )
    {
        if ( nIndex == byIndex )
            return *it;
    }
    return NULL;
}

// 0x784FE0: a NULL entry stays in the list.
void CGInterface::DeleteTransientItem(BYTE byIndex)
{
    int nIndex = 0;
    for ( LList<CSOItem*>::Type::iterator it = m_listTransientItems.begin();
          it != m_listTransientItems.end(); ++it, ++nIndex )
    {
        if ( nIndex == byIndex )
        {
            if ( CSOItem* pItem = *it )
            {
                m_listTransientItems.erase(it);
                delete pItem;   // ~CSOItem (0x8BEDD0) + free
            }
            return;
        }
    }
}

// --- camera ---

// 0x78DB20
void CGInterface::SetCameraDistanceBoth(float fDistance)
{
    m_fCameraDistance = fDistance;
    m_fCameraZoom = fDistance;
}

// --- panels ---

// 0x799140
BOOL CGInterface::IsWndVisible(int nId)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(nId, true);
    return pWnd && pWnd->IsVisible();
}

// 0x7992C0
void CGInterface::HideMainPopupWnd()
{
    m_pMainPopupWnd->SetVisible(0);
}

// 0x799520
CGWndBase* CGInterface::FindWnd177Child646()
{
    return g_NInterfaceResource.GetInterface(NIF_WINDOW_177)->FindChildById(WND177_CHILD_646);
}

// 0x799540 (the inlined 0x58EEA0)
CGWndBase* CGInterface::FindWnd177Child700()
{
    return g_NInterfaceResource.GetInterface(NIF_WINDOW_177)->FindChildById(WND177_CHILD_700);
}

// 0x799B70
void CGInterface::CloseServerEventWnd()
{
    if ( g_NInterfaceResource.GetInterface(NIF_SERVER_EVENT) )
        g_NInterfaceResource.RemoveInterface(NIF_SERVER_EVENT);
}

// 0x799BC0
void CGInterface::ToggleReputationWnd(BYTE bOpen)
{
    CNIFWnd* pWnd = g_NInterfaceResource.GetInterface(NIF_REPUTATION);   // inlined 0x799970
    if ( bOpen )
    {
        if ( !pWnd )
            g_NInterfaceResource.LoadInterfaceFile("res_ui\\reputation.2dt", this, false);
    }
    else if ( pWnd )
    {
        g_NInterfaceResource.RemoveInterface(NIF_REPUTATION);
    }
}

// 0x799C80
void CGInterface::ToggleQuestReWnd(BYTE bOpen)
{
    CNIFWnd* pWnd = g_NInterfaceResource.GetInterface(NIF_QUEST_RE);   // inlined 0x7995B0
    if ( bOpen )
    {
        if ( !pWnd )
            g_NInterfaceResource.LoadInterfaceFile("res_ui\\quest_re.2dt", this, false);
    }
    else if ( pWnd )
    {
        g_NInterfaceResource.RemoveInterface(NIF_QUEST_RE);
    }
}

// 0x7990E0
void CGInterface::ToggleQuestListWindow()
{
    if ( g_NInterfaceResource.GetInterface(NIF_QUEST_LIST)->IsVisible() )
        g_NInterfaceResource.GetInterface(NIF_QUEST_LIST)->SetVisible(0);
    else
        g_NInterfaceResource.GetInterface(NIF_QUEST_LIST)->SetVisible(1);
}

// --- simple message boxes ---

// 0x7887E0
CGWnd* CGInterface::GetSimpleMsgBox(DWORD dwBoxId)
{
    LMap<DWORD, CGWnd*>::Type::iterator it = m_mapSimpleMsgBox.find(dwBoxId);
    if ( it == m_mapSimpleMsgBox.end() )
        return NULL;
    return it->second;
}

// 0x788750
void CGInterface::CloseSimpleMsgBox(DWORD dwBoxId)
{
    LMap<DWORD, CGWnd*>::Type::iterator it = m_mapSimpleMsgBox.find(dwBoxId);
    if ( it == m_mapSimpleMsgBox.end() )
    {
        if ( !BSAssertDialog(5826, s_szSourceFile, "it != m_mapSimpleMsgBox.end()") )
            __debugbreak();
    }
    CGWnd::ScheduleWindowDelete(it->second);
    m_mapSimpleMsgBox.erase(it);
}

// =====================================================================================================
// The panel windows (GInterfaceWndRelation.cpp of the original)
// =====================================================================================================

namespace
{
    const char* const s_szWndRelationFile = "D:\\vss-od\\Silkroad\\Client\\client\\GInterfaceWndRelation.cpp";
    // byte_DB9E0C (CP949: "used item slot(%d)").
    const char s_szUsedItemSlot[]      = "\xbb\xe7\xbf\xeb\xb5\xc8 \xbe\xc6\xc0\xcc\xc5\xdb \xbd\xbd\xb7\xd4(%d)";
    // byte_DB9DA0 / byte_DB9D8C (CP949: "opened / closed the item mall.").
    const char s_szItemMallOpened[]    = "\xbe\xc6\xc0\xcc\xc5\xdb\xb8\xf4\xc0\xbb \xbf\xad\xbe\xfa\xb4\xd9.";
    const char s_szItemMallClosed[]    = "\xbe\xc6\xc0\xcc\xc5\xdb\xb8\xf4\xc0\xbb \xb4\xdd\xbe\xd2\xb4\xd9.";
    const int  PLAYER_MODEL_SLOT_LINE  = 1165;   // GInterfaceWndRelation.cpp lines of the slot asserts
    const int  WHOLE_CHAT_SLOT_LINE    = 1221;
    const int  WHOLE_CHAT_COUNT_UNSET  = -1;

    const int  PANEL_INVENTORY         = 70;
    const int  PANEL_72                = 72;
    const int  PANEL_SKILL             = 73;
    const int  PANEL_QUEST             = 75;
    const int  PANEL_77                = 77;
    const int  GAME_GUIDE_X            = 230;
    const int  GAME_GUIDE_Y            = 80;
    const int  PANEL_74                = 74;
    const int  EXT_QUICK_SLOT_RIGHT    = 26;    // default place: right edge - width - 26, y 181
    const int  EXT_QUICK_SLOT_Y        = 181;

    // The panel getters of the toggles (the original passes the CIFMainPopup getters themselves).
    CGWnd* InventoryPanel(CIFMainPopup* pPopup)       { return pPopup->GetInventory(); }
    CGWnd* PartyPanel(CIFMainPopup* pPopup)           { return pPopup->GetPartyWnd(); }
    CGWnd* SkillPanel(CIFMainPopup* pPopup)           { return reinterpret_cast<CGWnd*>(pPopup->GetSkillWnd()); }   // the view is the panel
    CGWnd* PlayerInfoPanel(CIFMainPopup* pPopup)      { return pPopup->GetPlayerInfoWnd(); }
    CGWnd* ApprenticeShipPanel(CIFMainPopup* pPopup)  { return pPopup->GetApprenticeShipWnd(); }

    // The main popup panel toggles: hide the popup when it already shows nPanelId, else show it and
    // switch to that panel unless the panel is already visible.
    void ToggleMainPopupPanel(CGInterface* pInterface, int nPanelId, CGWnd* (*pfnGetPanel)(CIFMainPopup*))
    {
        CGWnd* pPopupWnd = pInterface->m_pMainPopupWnd;
        CIFMainPopup* pPopup = static_cast<CIFMainPopup*>(pPopupWnd);
        if ( pPopupWnd->IsVisible() && pPopup->IsPanelShown(nPanelId) )
        {
            pPopupWnd->SetVisible(0);
        }
        else
        {
            pPopupWnd->SetVisible(1);
            if ( !pfnGetPanel(pPopup)->IsVisible() )
                pPopup->SetPanel(nPanelId);
        }
        pInterface->OnWndToggled(pPopupWnd);
    }

    // The show-only variant (0x79AF20 / 0x79AF70).
    void ShowMainPopupPanel(CGInterface* pInterface, int nPanelId, CGWnd* (*pfnGetPanel)(CIFMainPopup*))
    {
        CGWnd* pPopupWnd = pInterface->m_pMainPopupWnd;
        CIFMainPopup* pPopup = static_cast<CIFMainPopup*>(pPopupWnd);
        pPopupWnd->SetVisible(1);
        if ( !pfnGetPanel(pPopup)->IsVisible() )
            pPopup->SetPanel(nPanelId);
        pInterface->OnWndToggled(pPopupWnd);
    }
}

// 0x79A8D0
BOOL CGInterface::GetSavedWndPosition(int nId, POINT* pPos, BOOL bClamp)
{
    LMap<DWORD, POINT>::Type::iterator it = m_mapWndPositions.find(nId);
    if ( it == m_mapWndPositions.end() )
        return FALSE;
    *pPos = it->second;
    CIFWnd* pWnd = bClamp ? m_windows.FindValueByKey(nId, true) : NULL;
    if ( pWnd )
    {
        const int nScreenWidth  = GetCurrentDisplayConfig()->nScreenWidth;
        const int nScreenHeight = GetCurrentDisplayConfig()->nScreenHeight;
        SIZE size;
        pWnd->GetSize(&size);
        if ( size.cx + pPos->x > nScreenWidth )
            pPos->x = nScreenWidth - size.cx;
        if ( size.cy + pPos->y > nScreenHeight )
            pPos->y = nScreenHeight - size.cy;
    }
    return TRUE;
}

// 0x79AC50
void CGInterface::CenterWndAndSavePosition(int nId, CGWnd* pParent)
{
    if ( !pParent )
        pParent = g_pCGInterface;
    const int nCenterX = GetCurrentDisplayConfig()->nScreenWidth / 2;
    const int nCenterY = GetCurrentDisplayConfig()->nScreenHeight / 2;
    CGWnd* pWnd = pParent->GetChildById(nId);
    if ( !pWnd )
        return;
    RECT rc;
    pWnd->GetRect(&rc);   // {x, y, cx, cy}
    const int x = nCenterX - rc.right / 2;
    const int y = nCenterY - rc.bottom / 2;
    static_cast<CIFWnd*>(pWnd)->MoveToAlias(x, y);   // slot 39
    SaveWndPosition(nId, x, y);
}

// 0x798BE0
void CGInterface::CenterNifWndOnScreen(CNIFWnd* pWnd)
{
    const int nCenterX = GetCurrentDisplayConfig()->nScreenWidth / 2;
    const int nCenterY = GetCurrentDisplayConfig()->nScreenHeight / 2;
    RECT rc;
    pWnd->GetRect(&rc);
    pWnd->MoveToAlias(nCenterX - rc.right / 2, nCenterY - rc.bottom / 2);   // slot 39
}

// 0x798C50
void CGInterface::CenterNifWnd(DWORD dwNifId)
{
    CNIFWnd* pWnd = g_NInterfaceResource.GetInterface(dwNifId);
    if ( !pWnd )
        return;
    const int nCenterX = GetCurrentDisplayConfig()->nScreenWidth / 2;
    const int nCenterY = GetCurrentDisplayConfig()->nScreenHeight / 2;
    RECT rc;
    pWnd->GetRect(&rc);
    pWnd->MoveToAlias(nCenterX - rc.right / 2, nCenterY - rc.bottom / 2);   // slot 39
}

// 0x79ABE0
void CGInterface::ToggleWorldMapGuide()
{
    if ( GetWorldMapWnd() )
    {
        g_NInterfaceResource.GetInterface(NIF_WORLD_MAP)->ToggleVisible();
        OnWndToggled(g_NInterfaceResource.GetInterface(NIF_WORLD_MAP));   // the twin 0x79AB80
    }
    else
    {
        g_NInterfaceResource.LoadInterfaceFile("res_ui\\worldmapguide.2dt", this, false);
    }
    CenterNifWnd(NIF_WORLD_MAP);
}

// --- the main popup panels ---

// 0x79B020
void CGInterface::ToggleInventoryPanel()
{
    ToggleMainPopupPanel(this, PANEL_INVENTORY, InventoryPanel);
}

// 0x79AF20
void CGInterface::ShowInventoryPanel()
{
    ShowMainPopupPanel(this, PANEL_INVENTORY, InventoryPanel);
}

// 0x79AE90
void CGInterface::ToggleWindow72()
{
    ToggleMainPopupPanel(this, PANEL_72, PartyPanel);
    g_GlobalDataManager.RequestWindowGuide(PANEL_72);
}

// 0x79AE00
void CGInterface::ToggleSkillPanel()
{
    ToggleMainPopupPanel(this, PANEL_SKILL, SkillPanel);
}

// 0x79ACE0
void CGInterface::ToggleQuestPanel()
{
    ToggleMainPopupPanel(this, PANEL_QUEST, PlayerInfoPanel);
}

// 0x79B0B0
void CGInterface::ToggleWindow77()
{
    ToggleMainPopupPanel(this, PANEL_77, ApprenticeShipPanel);
    g_GlobalDataManager.RequestWindowGuide(PANEL_77);
}

// 0x79AF70
void CGInterface::ShowPanel77()
{
    ShowMainPopupPanel(this, PANEL_77, ApprenticeShipPanel);
    g_GlobalDataManager.RequestWindowGuide(PANEL_77);
}

// 0x79AFD0: show the main popup (control 25) when it is hidden, else hide it.
void CGInterface::ToggleMainPopupWnd()
{
    m_pMainPopupWnd->SetVisible(m_pMainPopupWnd->IsVisible() ? 0 : 1);
    OnWndToggled(m_pMainPopupWnd);
}

// --- the section windows ---

namespace
{
    // The inlined section steps: create the controls of pszSection under the interface (then its window
    // nId), destroy them again, and the close sound.
    CIFWnd* CreateSectionWindow(CGInterface* pInterface, const char* pszSection, int nId)
    {
        pInterface->m_windows.CreateControlsFromLayout(LString(pszSection), pInterface);
        return pInterface->m_windows.FindValueByKey(nId, true);
    }

    void DestroySection(CGInterface* pInterface, const char* pszSection)
    {
        pInterface->m_windows.DestroyControlsFromLayout(LString(pszSection));
    }

    void PlayCloseSound()
    {
        g_pSoundBody->PlayUiSound(L"snd_window_close");
    }
}

// 0x79B140
void CGInterface::ToggleGameGuideWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_GAME_GUIDE, true);
    if ( bOpen )
    {
        if ( pWnd )
        {
            pWnd->SetVisible(1);
            return;
        }
        pWnd = CreateSectionWindow(this, "GameGuide", WND_GAME_GUIDE);
        pWnd->MoveTo(GAME_GUIDE_X, GAME_GUIDE_Y);   // slot 38
        pWnd->SetVisible(1);
        g_pCGInterface->OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        POINT pt;
        pWnd->GetPosition(&pt);
        SaveWndPosition(WND_GAME_GUIDE, pt.x, pt.y);
        pWnd->SetVisible(0);
        pWnd->GetParent()->SetFocusWindow();
        g_pCGInterface->OnWndToggled(pWnd);
        DestroySection(this, "GameGuide");
    }
}

// 0x79B270
void CGInterface::ShowQuestInfo(BYTE bOpen)
{
    if ( !bOpen )
    {
        PlayCloseSound();
        DestroySection(this, "QuestInfo");
        return;
    }
    if ( GetQuestInfoWindow() )
    {
        if ( !GetQuestInfoWindow()->IsVisible() )
            return;
        static_cast<CIFQuestInfo*>(m_windows.FindValueByKey(CONTROL_QUEST_INFO, true))->RebuildQuestEntries();
    }
    else
    {
        CreateSectionWindow(this, "QuestInfo", CONTROL_QUEST_INFO);
        static_cast<CIFQuestInfo*>(m_windows.FindValueByKey(CONTROL_QUEST_INFO, true))->RebuildQuestEntries();
        CenterWndAndSavePosition(CONTROL_QUEST_INFO, NULL);
        m_windows.FindValueByKey(CONTROL_QUEST_INFO, true)->SetVisible(1);
    }
    OnWndToggled(m_windows.FindValueByKey(CONTROL_QUEST_INFO, true));
}

// 0x79B380
void CGInterface::ToggleGuildNotifyWriteWnd(BYTE bOpen, int nNoticeType)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_GUILD_NOTIFY_WRITE, true);   // inlined 0x7995C0
    if ( bOpen )
    {
        if ( pWnd )
            return;
        CreateSectionWindow(this, "GuildNotifyWrite", WND_GUILD_NOTIFY_WRITE);
        CenterWndAndSavePosition(WND_GUILD_NOTIFY_WRITE, NULL);
        m_windows.FindValueByKey(WND_GUILD_NOTIFY_WRITE, true)->SetVisible(1);
        OnWndToggled(m_windows.FindValueByKey(WND_GUILD_NOTIFY_WRITE, true));
        if ( CIFWnd* pNew = m_windows.FindValueByKey(WND_GUILD_NOTIFY_WRITE, true) )
            static_cast<CIFGuildNotifyWrite*>(pNew)->SetNoticeType((BYTE)nNoticeType);
    }
    else if ( pWnd )
    {
        PlayCloseSound();
        m_windows.FindValueByKey(WND_GUILD_NOTIFY_WRITE, true)->SetVisible(0);
        DestroySection(this, "GuildNotifyWrite");
    }
}

// 0x79B490
void CGInterface::ToggleGuildLevelUpWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_GUILD_LEVEL_UP, true);   // inlined 0x7995D0
    if ( bOpen )
    {
        if ( pWnd )
            return;
        CreateSectionWindow(this, "GuildLevelUp", WND_GUILD_LEVEL_UP);
        CenterWndAndSavePosition(WND_GUILD_LEVEL_UP, NULL);
        m_windows.FindValueByKey(WND_GUILD_LEVEL_UP, true)->SetVisible(1);
        OnWndToggled(m_windows.FindValueByKey(WND_GUILD_LEVEL_UP, true));
    }
    else if ( pWnd )
    {
        PlayCloseSound();
        m_windows.FindValueByKey(WND_GUILD_LEVEL_UP, true)->SetVisible(0);
        DestroySection(this, "GuildLevelUp");
    }
}

// 0x79B580
void CGInterface::ToggleNewItemMallWnd(int bShow)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_NEW_ITEM_MALL, true);   // inlined 0x7995E0
    if ( bShow )
    {
        if ( pWnd )
            return;
        CreateSectionWindow(this, "NewItemMall", WND_NEW_ITEM_MALL);
        CenterWndAndSavePosition(WND_NEW_ITEM_MALL, NULL);
        m_windows.FindValueByKey(WND_NEW_ITEM_MALL, true)->SetVisible(1);
        OnWndToggled(m_windows.FindValueByKey(WND_NEW_ITEM_MALL, true));
        BSDebugOutput(s_szItemMallOpened);
    }
    else if ( pWnd )
    {
        PlayCloseSound();
        m_windows.FindValueByKey(WND_NEW_ITEM_MALL, true)->SetVisible(0);
        DestroySection(this, "NewItemMall");
        BSDebugOutput(s_szItemMallClosed);
    }
}

// 0x79B690
void CGInterface::ToggleSkillWithdrawalWnd(BYTE bOpen, int nWithdrawalType)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_SKILL_WITHDRAWAL, true);   // inlined 0x799570
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "SkillWithdrawal", WND_SKILL_WITHDRAWAL);
        static_cast<CIFSkillWithdrawal*>(pWnd)->SetWithdrawalType((BYTE)nWithdrawalType);
        CenterWndAndSavePosition(WND_SKILL_WITHDRAWAL, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        PlayCloseSound();
        pWnd->SetVisible(0);
        pWnd->GetParent()->SetFocusWindow();
        DestroySection(this, "SkillWithdrawal");
        if ( m_pPendingItemRecord )
            m_pPendingItemRecord = NULL;
    }
}

// 0x79B790
void CGInterface::ShowPlayerModelChange(BYTE bOpen, int nInventorySlot)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_PLAYER_MODEL_CHANGE, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "ChangePlayerModel", WND_PLAYER_MODEL_CHANGE);
        CenterWndAndSavePosition(WND_PLAYER_MODEL_CHANGE, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
        if ( nInventorySlot < 0
             && !BSAssertDialog(PLAYER_MODEL_SLOT_LINE, s_szWndRelationFile, s_szUsedItemSlot, nInventorySlot) )
            __debugbreak();
        static_cast<CIFChangePlayerModel*>(pWnd)->SetInventorySlot(nInventorySlot);
    }
    else if ( pWnd )
    {
        PlayCloseSound();
        pWnd->SetVisible(0);
        DestroySection(this, "ChangePlayerModel");
    }
}

// 0x79B8A0
void CGInterface::ShowWholeChat(BYTE bOpen, int nInventorySlot)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_WHOLE_CHAT, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "WholeChat", WND_WHOLE_CHAT);
        CenterWndAndSavePosition(WND_WHOLE_CHAT, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
        if ( nInventorySlot < 0
             && !BSAssertDialog(WHOLE_CHAT_SLOT_LINE, s_szWndRelationFile, s_szUsedItemSlot, nInventorySlot) )
            __debugbreak();
        static_cast<CIFWholeChat*>(pWnd)->SetInventorySlot(nInventorySlot);
        static_cast<CIFWholeChat*>(pWnd)->UpdateRemainingCount(WHOLE_CHAT_COUNT_UNSET);
    }
    else if ( pWnd )
    {
        PlayCloseSound();
        pWnd->SetVisible(0);
        DestroySection(this, "WholeChat");
    }
}

// 0x79B9B0
void CGInterface::ToggleGuildMasterElectionWnd(BYTE bOpen, int nArg, int nIndex)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_GUILD_MASTER_ELECTION, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "GuildMasterElection", WND_GUILD_MASTER_ELECTION);
        if ( !nArg || nIndex == -1 )
        {
            DestroySection(this, "GuildMasterElection");
            return;
        }
        static_cast<CIFGuildMasterElection*>(pWnd)->ResetListAndFill(nArg, nIndex);
        CenterWndAndSavePosition(WND_GUILD_MASTER_ELECTION, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        PlayCloseSound();
        pWnd->SetVisible(0);
        DestroySection(this, "GuildMasterElection");
    }
}

// 0x79BAD0
void CGInterface::ToggleGuildMasterLeaveWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_GUILD_MASTER_LEAVE, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "GuildMasterLeave", WND_GUILD_MASTER_LEAVE);
        CenterWndAndSavePosition(WND_GUILD_MASTER_LEAVE, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        PlayCloseSound();
        pWnd->SetVisible(0);
        DestroySection(this, "GuildMasterLeave");
    }
}

// 0x79BBB0
void CGInterface::ToggleRequestGuildWarWnd(BYTE bOpen, BYTE byDialogMode)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_REQUEST_GUILD_WAR, true);
    if ( bOpen )
    {
        // An open dialog is closed and rebuilt for the new mode.
        if ( pWnd )
        {
            pWnd->CloseWindow();   // slot 43
            DestroySection(this, "RequestGuildWar");
        }
        pWnd = CreateSectionWindow(this, "RequestGuildWar", WND_REQUEST_GUILD_WAR);
        if ( static_cast<CIFRequestGuildWar*>(pWnd)->SetDialogMode(byDialogMode) )
        {
            CenterWndAndSavePosition(WND_REQUEST_GUILD_WAR, NULL);
            pWnd->SetVisible(1);
            OnWndToggled(pWnd);
            return;
        }
        pWnd = m_windows.FindValueByKey(WND_REQUEST_GUILD_WAR, true);
    }
    if ( pWnd )
    {
        pWnd->CloseWindow();
        DestroySection(this, "RequestGuildWar");
    }
}

// 0x79C060
void CGInterface::ToggleGhachaWindow(BYTE bOpen)
{
    if ( bOpen )
    {
        if ( g_NInterfaceResource.GetInterface(NIF_ENCHANT) )   // inlined 0x799580
            ToggleEnchantWnd(0);
        if ( m_windows.FindValueByKey(WND_GHACHA, true) )    // inlined 0x799660
            return;
        CreateSectionWindow(this, "Ghacha", WND_GHACHA);
        CenterWndAndSavePosition(WND_GHACHA, NULL);
        m_windows.FindValueByKey(WND_GHACHA, true)->SetVisible(0);   // created hidden
        OnWndToggled(m_windows.FindValueByKey(WND_GHACHA, true));
    }
    else if ( CIFWnd* pWnd = m_windows.FindValueByKey(WND_GHACHA, true) )
    {
        PlayCloseSound();
        pWnd->SetVisible(0);
        DestroySection(this, "Ghacha");
    }
}

// 0x79C330
void CGInterface::TogglePartyMatchReqJoinWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_PARTY_MATCH_REQ_JOIN, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "PartyMatchReqJoin", WND_PARTY_MATCH_REQ_JOIN);
        CenterWndAndSavePosition(WND_PARTY_MATCH_REQ_JOIN, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        PlayCloseSound();
        pWnd->SetVisible(0);
        DestroySection(this, "PartyMatchReqJoin");
    }
}

// 0x79C420
void CGInterface::ToggleMentorMatchWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_MENTOR_MATCH, true);   // inlined 0x7996C0
    if ( bOpen )
    {
        if ( pWnd )
            return;
        CreateSectionWindow(this, "MentorMatch", WND_MENTOR_MATCH);
        CenterWndAndSavePosition(WND_MENTOR_MATCH, NULL);
        m_windows.FindValueByKey(WND_MENTOR_MATCH, true)->SetVisible(1);
        OnWndToggled(m_windows.FindValueByKey(WND_MENTOR_MATCH, true));
    }
    else if ( pWnd && !static_cast<CIFMentorMatch*>(pWnd)->IsJoinProgressOpen() )   // 0x769530
    {
        // Not while its sub window 200 is open; the controls go without a hide.
        PlayCloseSound();
        DestroySection(this, "MentorMatch");
    }
}

// 0x79C510
void CGInterface::ToggleGuildSummonReqWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_GUILD_SUMMON_REQ, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "GuildSummonReq", WND_GUILD_SUMMON_REQ);
        CenterWndAndSavePosition(WND_GUILD_SUMMON_REQ, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        PlayCloseSound();
        pWnd->SetVisible(0);
        DestroySection(this, "GuildSummonReq");
    }
}

// 0x79C750
void CGInterface::ToggleAutoPotionWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_AUTO_POTION, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "AutoPotion", WND_AUTO_POTION);
        CenterWndAndSavePosition(WND_AUTO_POTION, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        POINT pt;
        pWnd->GetPosition(&pt);
        SaveWndPosition(WND_AUTO_POTION, pt.x, pt.y);
        pWnd->SetVisible(0);
        OnWndToggled(pWnd);
        DestroySection(this, "AutoPotion");
    }
}

// 0x79C850
void CGInterface::ToggleJobAliasWnd(BYTE bOpen, BYTE byMode, int nArg)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_JOB_ALIAS, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "JobAlias", WND_JOB_ALIAS);
        static_cast<CIFJobAlias*>(pWnd)->SetMode(byMode, nArg);
        CenterWndAndSavePosition(WND_JOB_ALIAS, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        pWnd->SetVisible(0);
        OnWndToggled(pWnd);
        DestroySection(this, "JobAlias");
    }
}

// 0x79C930
void CGInterface::ToggleJobActiveRankWnd(BYTE bOpen, int nJobType)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_JOB_ACTIVE_RANK, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "JobActiveRank", WND_JOB_ACTIVE_RANK);
        static_cast<CIFJobRank*>(pWnd)->SetJobType((BYTE)nJobType);
        CenterWndAndSavePosition(WND_JOB_ACTIVE_RANK, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        pWnd->SetVisible(0);
        OnWndToggled(pWnd);
        DestroySection(this, "JobActiveRank");
    }
}

// 0x79CA10
void CGInterface::ToggleJobContributionRankWnd(BYTE bOpen, BYTE byJobType)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_JOB_CONTRIBUTION_RANK, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "JobContributionRank", WND_JOB_CONTRIBUTION_RANK);
        static_cast<CIFJobContributionRank*>(pWnd)->SetJobType(byJobType);
        CenterWndAndSavePosition(WND_JOB_CONTRIBUTION_RANK, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        pWnd->SetVisible(0);
        OnWndToggled(pWnd);
        DestroySection(this, "JobContributionRank");
    }
}

// --- the battle arena manager / targeting ---

// 0x7793C0
CBattleArenaMgr* CGInterface::GetOrCreateBattleArena()
{
    if ( !m_pBattleArena )
        m_pBattleArena = new CBattleArenaMgr();
    return m_pBattleArena;
}

// 0x779430
void CGInterface::DestroyBattleArena()
{
    if ( m_pBattleArena )
    {
        delete m_pBattleArena;   // slot 0, flags 1
        m_pBattleArena = NULL;
    }
}

// 0x779260
void CGInterface::SetTargetingMode(int nMode)
{
    if ( !nMode )
    {
        m_pSelectionDecal->m_bShown = FALSE;
        m_pSelectionDecal->m_dwTrackedGID = 0;
    }
    m_nTargetingMode = nMode;
}

// --- the guild records / camera and world map refresh ---


namespace
{
    const int CONTROL_MINIMAP = 10;
}

// 0x785060
void CGInterface::ClearGuilds()
{
    for ( LMap<DWORD, SGuildRecord*>::Type::iterator it = m_mapGuilds.begin(); it != m_mapGuilds.end(); ++it )
    {
        g_guildManager.ReleaseGuild(it->second);
        NotifyBoundControls(it->first, NULL, NULL);   // 0x4FEA80 (CGame.cpp)
    }
    m_mapGuilds.clear();
}

// 0x777A70
void CGInterface::RefreshCameraAndWorldMap(BYTE bCamera, BYTE bWorldMap)
{
    if ( !g_pLocalPlayer || m_bCameraFlag3CE )
        return;
    if ( bCamera )
    {
        // The follow-camera update must not consume the frame time.
        const float fElapsed = g_fElapsedTime;
        UpdateFollowCamera();
        g_fElapsedTime = fElapsed;
    }
    if ( !bWorldMap )
        return;
    // CIFMinimap (control 10) / CNIFWorldMap (NIF 28): follow the local player.
    static_cast<CIFMinimap*>(m_windows.FindValueByKey(CONTROL_MINIMAP, true))->UpdateMapRegion(false);
    if ( !GetWorldMapWnd() )
    {
        g_NInterfaceResource.LoadInterfaceFile("res_ui\\worldmapguide.2dt", this, false);
        g_NInterfaceResource.GetInterface(NIF_WORLD_MAP)->ToggleVisible();
    }
    else if ( !GetWorldMapWnd() )
    {
        return;
    }
    static_cast<CNIFWorldMap*>(g_NInterfaceResource.GetInterface(NIF_WORLD_MAP))->UpdatePlayerMapPosition(0);
}

// 0x79CAF0
void CGInterface::TogglePrevJobInfoWnd(BYTE bOpen, BYTE byA, int nA, BYTE byB, int nB, BYTE byC, int nC)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_PREV_JOB_INFO, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "PrevJobInfo", WND_PREV_JOB_INFO);
        static_cast<CIFPrevJobInfo*>(pWnd)->SetJobProgress(byA, nA, byB, nB, byC, nC);
        CenterWndAndSavePosition(WND_PREV_JOB_INFO, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        pWnd->SetVisible(0);
        OnWndToggled(pWnd);
        DestroySection(this, "PrevJobInfo");
    }
}

// --- the fortress windows (no open / close sound, no restack) ---

// 0x79CD80 (300) / 0x79CF10 (301) / 0x79CBF0 (302): the shared body.
void CGInterface::ToggleFortressSectionWnd(BYTE bOpen, const char* pszSection, int nId)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(nId, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, pszSection, nId);
        CenterWndAndSavePosition(nId, NULL);
        pWnd->SetVisible(1);
    }
    else if ( pWnd )
    {
        pWnd->SetVisible(0);
        DestroySection(this, pszSection);
    }
}

// 0x79CD80
void CGInterface::ToggleTaxManagementWnd(BYTE bOpen)
{
    ToggleFortressSectionWnd(bOpen, "TaxManagement", WND_TAX_MANAGEMENT);
}

// 0x79CF10
void CGInterface::ToggleFortressMapWnd(BYTE bOpen)
{
    ToggleFortressSectionWnd(bOpen, "FortressMap", WND_FORTRESS_MAP);
}

// 0x79CBF0
void CGInterface::ToggleFortressBusinessWnd(BYTE bOpen)
{
    ToggleFortressSectionWnd(bOpen, "FortressBusiness", WND_FORTRESS_BUSINESS);
}

// 0x79CCB0
void CGInterface::ToggleFortressWarApplyWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_FORTRESS_WAR_APPLY, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "FortressWarApplyWnd", WND_FORTRESS_WAR_APPLY);
        CenterWndAndSavePosition(WND_FORTRESS_WAR_APPLY, NULL);
        pWnd->SetVisible(1);
        SetFortressWarApplyShown(1);
    }
    else if ( pWnd )
    {
        pWnd->SetVisible(0);
        SetFortressWarApplyShown(0);
        DestroySection(this, "FortressWarApplyWnd");
    }
}

// 0x79CE40: an open window only switches to the mode nMode.
void CGInterface::ToggleFortressMakeItemWnd(BYTE bOpen, int nMode)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_FORTRESS_MAKE_ITEM, true);
    if ( bOpen )
    {
        if ( !pWnd )
        {
            pWnd = CreateSectionWindow(this, "FortressMakeItem", WND_FORTRESS_MAKE_ITEM);
            CenterWndAndSavePosition(WND_FORTRESS_MAKE_ITEM, NULL);
            pWnd->SetVisible(1);
        }
        static_cast<CIFFortressMakeItemWnd*>(pWnd)->SetModeAndFillTabs((BYTE)nMode);
    }
    else if ( pWnd )
    {
        pWnd->SetVisible(0);
        DestroySection(this, "FortressMakeItem");
    }
}

// 0x79CFD0: the opened window (made top-level, no restack); NULL otherwise.
CIFWnd* CGInterface::ShowCheckConfirm(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(CONTROL_CHECK_CONFIRM, true);
    if ( bOpen )
    {
        if ( pWnd )
            return NULL;
        pWnd = CreateSectionWindow(this, "CheckConfirmWnd", CONTROL_CHECK_CONFIRM);
        CenterWndAndSavePosition(CONTROL_CHECK_CONFIRM, NULL);
        pWnd->SetVisible(1);
        pWnd->AddToTopLevelList();
        return pWnd;
    }
    if ( pWnd )
    {
        pWnd->SetVisible(0);
        OnWndToggled(pWnd);
        DestroySection(this, "CheckConfirmWnd");
    }
    return NULL;
}

// 0x79D0A0: the opened window (made top-level); NULL otherwise.
CIFWnd* CGInterface::ShowSpecialtyDeal(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_SPECIALTY_DEAL, true);
    if ( bOpen )
    {
        if ( pWnd )
            return pWnd;
        pWnd = CreateSectionWindow(this, "SpecialtyDeal", WND_SPECIALTY_DEAL);
        CenterWndAndSavePosition(WND_SPECIALTY_DEAL, NULL);
        pWnd->SetVisible(1);
        pWnd->AddToTopLevelList();
        OnWndToggled(pWnd);
        return pWnd;
    }
    if ( pWnd )
    {
        pWnd->SetVisible(0);
        OnWndToggled(pWnd);
        DestroySection(this, "SpecialtyDeal");
    }
    return NULL;
}

// --- the apprenticeship / composite / grant windows: their close branch does not test the window ---

// 0x79D180
void CGInterface::ToggleApprenticeShipHonorRankWnd(BYTE bOpen)
{
    if ( bOpen )
    {
        if ( m_windows.FindValueByKey(WND_HONOR_RANK, true) )
            return;
        CIFWnd* pWnd = CreateSectionWindow(this, "ApprenticeShipHonorRankWnd", WND_HONOR_RANK);
        static_cast<CIFApprenticeShipHonorRanking*>(pWnd)->RefreshRanking();
        g_pCGInterface->CenterWndAndSavePosition(WND_HONOR_RANK, NULL);
        pWnd->SetVisible(1);
        g_pCGInterface->OnWndToggled(pWnd);
        return;
    }
    // Closing a window that is not open does nothing (the original dereferences NULL here and in
    // the three toggles below).
    CIFWnd* pOpen = m_windows.FindValueByKey(WND_HONOR_RANK, true);
    if ( !pOpen )
        return;
    pOpen->SetVisible(0);
    PlayCloseSound();
    DestroySection(this, "ApprenticeShipHonorRankWnd");
}

// 0x79D290
void CGInterface::ShowApprenticeshipJudge(BYTE bOpen)
{
    if ( bOpen )
    {
        if ( m_windows.FindValueByKey(WND_APPRENTICESHIP_JUDGE, true) )
            return;
        CreateSectionWindow(this, "ApprenticeShipJudge", WND_APPRENTICESHIP_JUDGE);
        CenterWndAndSavePosition(WND_APPRENTICESHIP_JUDGE, NULL);
        m_windows.FindValueByKey(WND_APPRENTICESHIP_JUDGE, true)->SetVisible(1);
        OnWndToggled(m_windows.FindValueByKey(WND_APPRENTICESHIP_JUDGE, true));
        return;
    }
    CIFWnd* pOpen = m_windows.FindValueByKey(WND_APPRENTICESHIP_JUDGE, true);
    if ( !pOpen )
        return;
    pOpen->SetVisible(0);
    PlayCloseSound();
    DestroySection(this, "ApprenticeShipJudge");
}

// 0x79D390
void CGInterface::ToggleCompositeItemWnd(BYTE bOpen, int nArg)
{
    if ( bOpen )
    {
        if ( m_windows.FindValueByKey(WND_COMPOSITE_ITEM, true) )
            return;
        CreateSectionWindow(this, "CompositeItem", WND_COMPOSITE_ITEM);
        g_pCGInterface->CenterWndAndSavePosition(WND_COMPOSITE_ITEM, NULL);
        static_cast<CIFCompositeItemWnd*>(m_windows.FindValueByKey(WND_COMPOSITE_ITEM, true))->PopulateCompositeChoices(nArg);
        m_windows.FindValueByKey(WND_COMPOSITE_ITEM, true)->SetVisible(1);
        g_pCGInterface->OnWndToggled(m_windows.FindValueByKey(WND_COMPOSITE_ITEM, true));
        return;
    }
    CIFWnd* pOpen = m_windows.FindValueByKey(WND_COMPOSITE_ITEM, true);
    if ( !pOpen )
        return;
    pOpen->SetVisible(0);
    PlayCloseSound();
    DestroySection(this, "CompositeItem");
}

// 0x79D4A0
void CGInterface::ToggleGrantMagicAttributeWnd(BYTE bOpen)
{
    if ( bOpen )
    {
        if ( m_windows.FindValueByKey(WND_GRANT_MAGIC_ATTRIBUTE, true) )
            return;
        CreateSectionWindow(this, "GrantMagicAttribute", WND_GRANT_MAGIC_ATTRIBUTE);
        g_pCGInterface->CenterWndAndSavePosition(WND_GRANT_MAGIC_ATTRIBUTE, NULL);
        m_windows.FindValueByKey(WND_GRANT_MAGIC_ATTRIBUTE, true)->SetVisible(1);
        g_pCGInterface->OnWndToggled(m_windows.FindValueByKey(WND_GRANT_MAGIC_ATTRIBUTE, true));
        return;
    }
    CIFWnd* pOpen = m_windows.FindValueByKey(WND_GRANT_MAGIC_ATTRIBUTE, true);
    if ( !pOpen )
        return;
    pOpen->SetVisible(0);
    PlayCloseSound();
    DestroySection(this, "GrantMagicAttribute");
}

// 0x79DB50: toggle the system menu (98).
void CGInterface::ToggleSystemMenu()
{
    m_windows.FindValueByKey(WND_SYSTEM_MENU, true)->ToggleVisible();
    OnWndToggled(m_windows.FindValueByKey(WND_SYSTEM_MENU, true));
}

// 0x79D5B0: hide the main popup when it shows panel 74, else show it on panel 74.
void CGInterface::ToggleWindow74()
{
    CIFMainPopup* pPopup = static_cast<CIFMainPopup*>(m_pMainPopupWnd);
    if ( m_pMainPopupWnd->IsVisible() && pPopup->IsPanelShown(PANEL_74) )
    {
        m_pMainPopupWnd->SetVisible(0);
    }
    else
    {
        m_pMainPopupWnd->SetVisible(1);
        pPopup->SetPanel(PANEL_74);
    }
    OnWndToggled(m_pMainPopupWnd);
}

// 0x79C600: the extension quick slot opens at its saved place, else at the right edge.
void CGInterface::ToggleExtQuickSlotWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_EXT_QUICK_SLOT, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        pWnd = CreateSectionWindow(this, "ExtQuickSlot", WND_EXT_QUICK_SLOT);
        POINT pt;
        if ( GetSavedWndPosition(WND_EXT_QUICK_SLOT, &pt, TRUE) )
        {
            pWnd->MoveTo(pt.x, pt.y);   // slot 38
        }
        else
        {
            SIZE size;
            pWnd->GetSize(&size);
            pWnd->MoveTo(GetCurrentDisplayConfig()->nScreenWidth - size.cx - EXT_QUICK_SLOT_RIGHT, EXT_QUICK_SLOT_Y);
        }
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else if ( pWnd )
    {
        POINT pt;
        pWnd->GetPosition(&pt);
        SaveWndPosition(WND_EXT_QUICK_SLOT, pt.x, pt.y);
        pWnd->SetVisible(0);
        OnWndToggled(pWnd);
        DestroySection(this, "ExtQuickSlot");
    }
}

// --- trade windows, the stall / open market / COS / storage / party match toggles ---

// 0x00EEC038
LVector<DWORD>::Type CGInterface::s_vecHiddenWindows;

// The enchant window (NIF 168): its tab page (+0x798) and socket window (+0x79C).

namespace
{
    const int   GUIDE_QUEST_ALARM      = 46;
    const BYTE  QUEST_COUNTRY_LEVEL_LIMIT = 40;   // up to this level only the country's quests
    const int   QUEST_REWARD_CX        = 376;
    const int   QUEST_REWARD_CY        = 384;
    const int   SERVER_EVENT_RIGHT     = 244;
    const int   SERVER_EVENT_Y         = 65;
    const int   SUMMONED_MOB_RIGHT     = 98;
    const int   SUMMONED_MOB_Y         = 187;
    const int   TRADE_WND_RAISE        = -60;
    const int   TEXT_NOT_IN_TOWN       = 0x3C49;   // the system message: not in a town
    const int   SYSMSG_TYPE_NOTICE     = 10;
    const DWORD SYSMSG_COLOR           = 0xFFDBC99B;


    // The stdcall forwarder 0xB90DB0 of CGWndBase::TranslateSubtree, used to lift the trade windows.
    void LiftTradeWindow(CGWnd* pWnd)
    {
        pWnd->TranslateSubtree(0, TRADE_WND_RAISE);
    }
}

// 0x77C8E0
BOOL CGInterface::IsUiBlockingInput(BYTE bCheckHiddenWindows)
{
    if ( !m_set4FC.empty() || g_NInterfaceResource.GetInterface(NIF_ENCHANT) )
        return TRUE;
    CIFWnd* pStall = m_windows.FindValueByKey(WND_STALL, true);
    if ( pStall && pStall->IsVisible() )
        return TRUE;
    if ( m_windows.FindValueByKey(WND_GHACHA, true) || g_NInterfaceResource.GetInterface(NIF_STALL_NETWORK) )
        return TRUE;
    if ( static_cast<CIFDelayGaugeBoard*>(m_windows.FindValueByKey(WND_BUSY_40, true))->m_bCasting )
        return TRUE;
    CIFWnd* pExchange = m_windows.FindValueByKey(WND_EXCHANGE, true);
    if ( pExchange && pExchange->IsVisible() )
        return TRUE;
    CNIFWnd* pOpenMarket = g_NInterfaceResource.GetInterface(NIF_OPEN_MARKET_WND);
    if ( pOpenMarket && pOpenMarket->IsVisible() )
        return TRUE;
    return bCheckHiddenWindows && !s_vecHiddenWindows.empty();
}

// 0x798F60
void CGInterface::UpdateQuestAlarmIcon(BYTE bShow)
{
    CGWnd* pGuideManager = m_windows.FindValueByKey(CONTROL_ALARM_GUIDE, true);
    if ( bShow )
    {
        m_nQuestInfoCount = g_GlobalDataManager.CollectAvailableQuests(g_pLocalPlayer->m_byLevel,
                                                                      g_pLocalPlayer->m_pRefObj->byCountry,
                                                                      &m_listQuestInfo, QUEST_COUNTRY_LEVEL_LIMIT);
        if ( m_nQuestInfoCount )
        {
            static_cast<CAlramGuideMgrWnd*>(pGuideManager)->GetOrCreateGuideWindow(GUIDE_QUEST_ALARM);
            return;
        }
    }
    static_cast<CAlramGuideMgrWnd*>(pGuideManager)->RemoveGuideWindow(GUIDE_QUEST_ALARM);
}

// 0x799020
void CGInterface::ToggleStallNetworkWnd(BYTE bOpen)
{
    if ( bOpen )
    {
        if ( IsUiBlockingInput(FALSE) )
            return;
        // The local player's place (CIObject +0x74 .. +0x8B is a NavPlace).
        NavPlace place;
        place.dw00      = g_pLocalPlayer->m_dwUnknown74;
        place.dw04      = g_pLocalPlayer->m_dwUnknown78;
        place.wRegionID = g_pLocalPlayer->m_wRegionId;
        place.w0A       = g_pLocalPlayer->m_wPad7E;
        place.x         = g_pLocalPlayer->m_vLocalPos.x;
        place.y         = g_pLocalPlayer->m_vLocalPos.y;
        place.z         = g_pLocalPlayer->m_vLocalPos.z;
        if ( !g_pRegionManager->IsTown(&place) )
        {
            g_pCGInterface->ShowSystemMessage(SYSMSG_TYPE_NOTICE, TEXT_NOT_IN_TOWN, SYSMSG_COLOR, 0, 1);
            return;
        }
        if ( m_windows.FindValueByKey(WND_STALL, true) )
            return;
        g_NInterfaceResource.LoadInterfaceFile("res_ui\\stallnetwork.2dt", this, false);
        CenterNifWnd(NIF_STALL_NETWORK);
        return;
    }
    if ( CNIFStallNetwork::IsSearchRequested() )        // inlined 0x6BC690
    {
        g_InterfaceNetSender.SendOp7462();
        CNIFStallNetwork::SetSearchRequested(0);        // inlined 0x6BC6A0
    }
    g_NInterfaceResource.RemoveInterface(NIF_STALL_NETWORK);
}

// 0x799170
void CGInterface::ShowOpenMarketWindow(BYTE bShow)
{
    if ( bShow )
    {
        CNIFOpenMarket* pMarket = static_cast<CNIFOpenMarket*>(g_NInterfaceResource.GetInterface(NIF_OPEN_MARKET_WND));
        pMarket->SetVisible(1);
        pMarket->RequestTailReorder();
        pMarket->m_pSearchWnd->ResetSearch();
        pMarket->m_pRegistrationWnd->ResetPages();
        pMarket->m_pBalanceWnd->ResetPages();
        pMarket->ShowSearchPage();
        CenterNifWnd(NIF_OPEN_MARKET_WND);
        return;
    }
    if ( CNIFOpenMarketSearchWnd::IsSearchRequested() )
        CNIFOpenMarketSearchWnd::SetSearchRequested(0);
    g_NInterfaceResource.GetInterface(NIF_OPEN_MARKET_WND)->SetVisible(0);
    g_InterfaceNetSender.SendOpenMarketClose();
}

// 0x799260
void CGInterface::ShowOpenMarketRegistration(BYTE bShow)
{
    CNIFWnd* pWnd = g_NInterfaceResource.GetInterface(NIF_OPEN_MARKET);
    if ( !bShow )
    {
        pWnd->SetVisible(0);
        return;
    }
    pWnd->SetVisible(1);
    g_NInterfaceResource.GetInterface(NIF_OPEN_MARKET)->RequestTailReorder();
    CenterNifWnd(NIF_OPEN_MARKET);
}

// 0x799390
CGWnd* CGInterface::EnsureQuestRewardWnd()
{
    if ( CGWnd* pWnd = GetChildById(WND_QUEST_REWARD) )
        return pWnd;
    RECT rc = { m_nScreenX, m_nScreenY, QUEST_REWARD_CX, QUEST_REWARD_CY };   // {x, y, cx, cy}
    return CGWnd::CreateWnd(this, &g_CIFQuestRewardRuntimeClass, &rc, WND_QUEST_REWARD, 0);
}

// 0x799B10
void CGInterface::ShowServerEventWnd(int nEventId, int nProgress, int nMax)
{
    if ( !g_NInterfaceResource.GetInterface(NIF_SERVER_EVENT) )
    {
        CNIFWnd* pWnd = g_NInterfaceResource.LoadInterfaceFile("res_ui\\nifserverevent.2dt", this, false);
        pWnd->MoveTo(GetCurrentDisplayConfig()->nScreenWidth - SERVER_EVENT_RIGHT, SERVER_EVENT_Y);   // slot 38
    }
    static_cast<CNIFServerEvent*>(g_NInterfaceResource.GetInterface(NIF_SERVER_EVENT))
        ->SetEventProgress(nEventId, nProgress, nMax);
}

// 0x799EC0
void CGInterface::SetWindow99Texture(LString strTexture)
{
    CTextBoard* pBoard = m_windows.FindValueByKey(CONTROL_WINDOW_99, true);   // its text board (+0x84)
    pBoard->SetPrimaryTextureName(strTexture, 0, 0);   // slot 13
}

// 0x799F70
void CGInterface::ShowSummonedMobTimer(BYTE bShow, int nSeconds)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_SUMMONED_MOB_TIMER, true);
    if ( bShow )
    {
        if ( !pWnd )
        {
            m_windows.CreateControlsFromLayout(LString("TimerSummonedMob"), this);
            pWnd = m_windows.FindValueByKey(WND_SUMMONED_MOB_TIMER, true);
            pWnd->MoveTo(GetCurrentDisplayConfig()->nScreenWidth - SUMMONED_MOB_RIGHT, SUMMONED_MOB_Y);   // slot 38
            pWnd->SetVisible(1);
        }
        static_cast<CIFTimerSummonedMob*>(pWnd)->StartCountdown(nSeconds);
        return;
    }
    if ( pWnd )
    {
        pWnd->SetVisible(0);
        m_windows.DestroyControlsFromLayout(LString("TimerSummonedMob"));
    }
}

// 0x79A9B0
void CGInterface::SaveCommonWndPositions()
{
    for ( int i = 0; i < _countof(s_anSavedWndIds); ++i )
    {
        CIFWnd* pWnd = m_windows.FindValueByKey(s_anSavedWndIds[i], true);
        if ( !pWnd )
            continue;
        POINT pt;
        pWnd->GetPosition(&pt);
        SaveWndPosition(s_anSavedWndIds[i], pt.x, pt.y);
    }
}

// 0x79BCD0
void CGInterface::ToggleCOSWnd(BYTE bOpen, DWORD dwCosId, int nArg)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_COS, true);
    if ( bOpen )
    {
        if ( !pWnd )
        {
            m_windows.CreateControlsFromLayout(LString("COSWnd"), this);
            pWnd = m_windows.FindValueByKey(WND_COS, true);
            static_cast<CIFCOS*>(pWnd)->SetCosId(dwCosId, (BYTE)nArg);
            POINT pt;
            if ( GetSavedWndPosition(WND_COS, &pt, TRUE) )
                pWnd->MoveTo(pt.x, pt.y);   // slot 38
            else
                CenterWndAndSavePosition(WND_COS, NULL);
            pWnd->SetVisible(1);
            OnWndToggled(pWnd);
        }
        // (The original centres the window again here on every open, over the saved position.)
        return;
    }
    if ( !pWnd )
        return;
    POINT pt;
    pWnd->GetPosition(&pt);
    SaveWndPosition(WND_COS, pt.x, pt.y);
    pWnd->SetVisible(0);
    pWnd->GetParent()->SetFocusWindow();
    g_pCGInterface->OnWndToggled(pWnd);
    m_windows.DestroyControlsFromLayout(LString("COSWnd"));
}

// 0x79BE20
char CGInterface::ToggleStallWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_STALL, true);
    if ( !bOpen )
    {
        if ( pWnd )
        {
            pWnd->SetVisible(0);
            pWnd->GetParent()->SetFocusWindow();
            m_windows.DestroyControlsFromLayout(LString("IFStall"));
        }
        if ( g_NInterfaceResource.GetInterface(NIF_STALL_NETWORK) )
            static_cast<CNIFStallNetwork*>(g_NInterfaceResource.GetInterface(NIF_STALL_NETWORK))->SetStallButtonEnabled(1);
        return 1;
    }
    if ( IsUiBlockingInput(TRUE) )
        return 0;
    if ( !pWnd )
    {
        m_windows.CreateControlsFromLayout(LString("IFStall"), this);
        pWnd = m_windows.FindValueByKey(WND_STALL, true);
        g_pCGInterface->CenterWndAndSavePosition(WND_STALL, NULL);
        LiftTradeWindow(pWnd);
        pWnd->SetVisible(0);
        static_cast<CIFStall*>(pWnd)->ResetRows();
        if ( g_NInterfaceResource.GetInterface(NIF_STALL_NETWORK) )
            static_cast<CNIFStallNetwork*>(g_NInterfaceResource.GetInterface(NIF_STALL_NETWORK))->SetStallButtonEnabled(0);
    }
    return 1;
}

// 0x79BF40
void CGInterface::ToggleGuildStorageRoomWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_GUILD_STORAGE, true);
    if ( bOpen )
    {
        if ( pWnd )
        {
            pWnd->SetVisible(1);
            return;
        }
        m_windows.CreateControlsFromLayout(LString("GuildStorageRoom"), this);
        CenterWndAndSavePosition(WND_GUILD_STORAGE, NULL);
        m_windows.FindValueByKey(WND_GUILD_STORAGE, true)->SetVisible(1);
        OnWndToggled(m_windows.FindValueByKey(WND_GUILD_STORAGE, true));
        return;
    }
    if ( !pWnd )
        return;
    g_pSoundBody->PlayUiSound(L"snd_window_close");
    pWnd->SetVisible(0);
    m_windows.DestroyControlsFromLayout(LString("GuildStorageRoom"));
    // The original reads the value after the destroy request (the window itself is deleted later).
    g_InterfaceNetSender.SendOp7250Or7251(static_cast<CIFStorageRoom*>(pWnd)->m_dwStorageNpcId, 0);
}

// 0x79C170
void CGInterface::TogglePartyMatchWnd(BYTE bOpen)
{
    CIFWnd* pWnd = m_windows.FindValueByKey(WND_PARTY_MATCH, true);
    if ( bOpen )
    {
        if ( pWnd )
            return;
        m_windows.CreateControlsFromLayout(LString("PartyMatch"), this);
        CenterWndAndSavePosition(WND_PARTY_MATCH, NULL);
        m_windows.FindValueByKey(WND_PARTY_MATCH, true)->SetVisible(1);
        LiftTradeWindow(m_windows.FindValueByKey(WND_PARTY_MATCH, true));
        OnWndToggled(m_windows.FindValueByKey(WND_PARTY_MATCH, true));
        GetMainPopup()->GetPartyWnd()->SetSettingsButtonEnabled(0);
        GetMainPopup()->GetPartyWnd()->DestroySettingsDialog();
        return;
    }
    if ( !pWnd || static_cast<CIFPartyMatch*>(pWnd)->IsJoinProgressOpen() )
        return;
    g_pSoundBody->PlayUiSound(L"snd_window_close");
    pWnd->SetVisible(0);
    m_windows.DestroyControlsFromLayout(LString("PartyMatch"));
    // The original copies the local character's registration entry and tests its first byte: no own
    // registration shows control 21 of the party panel again.
    if ( !(BYTE)g_charDependentData.m_partyReg.m_entry.dwRegId )
        GetMainPopup()->GetPartyWnd()->SetSettingsButtonEnabled(1);
}

// 0x79DF10
void CGInterface::ToggleExchangeWnd(BYTE bOpen)
{
    m_by508 = bOpen;
    CIFWnd* pExchange = m_windows.FindValueByKey(WND_EXCHANGE, true);
    if ( bOpen )
    {
        pExchange->SetVisible(1);
        static_cast<CIFWnd*>(m_pMainPopupWnd)->SetVisible(1);
        GetMainPopup()->SetPanel(PANEL_INVENTORY);   // the popup is m_pMainPopupWnd (25)
        static_cast<CIFWnd*>(m_pMainPopupWnd)->RequestTailReorder();
        pExchange->RequestTailReorder();
        POINT pt;
        pExchange->GetPosition(&pt);
        pExchange->MoveToAlias(pt.x, pt.y);   // slot 39: re-place at its own position
        m_by509 = 0;
        static_cast<CIFExchange*>(pExchange)->Reset();
    }
    else
    {
        m_by509 = 0;
        pExchange->SetVisible(0);
    }
    OnWndToggled(m_windows.FindValueByKey(WND_EXCHANGE, true));
}

// 0x798E20
void CGInterface::ToggleEnchantWnd(int bShow)
{
    if ( bShow == 1 )
    {
        if ( !IsUiBlockingInput(TRUE) )
            g_NInterfaceResource.LoadInterfaceFile("res_ui\\nifenchantwnd.2dt", this, false);
        return;
    }
    CNIFWnd* pEnchant = g_NInterfaceResource.GetInterface(NIF_ENCHANT);
    if ( pEnchant )
    {
        CNIFEnchantWnd* pView = static_cast<CNIFEnchantWnd*>(pEnchant);
        CNIFAlchemyWnd* pTab = pView->m_pTabWnd;
        if ( pTab && pTab->m_bBusy && !pTab->IsActiveProcessing() )
            pTab->SendActiveCancelRequest();
        CNIFWnd* pSocket = pView->m_pSocketWnd;
        if ( pSocket )
        {
            static_cast<CNIFSocketWnd*>(pSocket)->CancelOperation();
            static_cast<CNIFSocketWnd*>(pSocket)->RemoveInterface850();
        }
    }
    g_pSoundBody->PlayUiSound(L"snd_window_close");
    g_NInterfaceResource.RemoveInterface(NIF_SOCKET);
    g_NInterfaceResource.RemoveInterface(NIF_ENCHANT);
}

// --- the Escape key ---

namespace
{
    const int   MSGBOX_TYPE_30         = 30;
    const int   CURSOR_SYSTEM_MENU     = 149;
}

// 0x79D620
void CGInterface::HandleEscape()
{
    if ( g_pCGInterface->m_nCursorOverride >= 0 )
    {
        SetCursor(-1);
        return;
    }
    CIFWnd* pSystemMenu = m_windows.FindValueByKey(WND_SYSTEM_MENU, true);
    if ( pSystemMenu->IsVisible() )
    {
        pSystemMenu->SetVisible(0);
        OnWndToggled(m_windows.FindValueByKey(WND_SYSTEM_MENU, true));
        return;
    }
    if ( !m_windows.FindValueByKey(WND_NEW_ITEM_MALL, true) && m_msgBoxManager.HasMessageBox(MSGBOX_TYPE_30) )
    {
        m_msgBoxManager.CloseMessageBox(MSGBOX_TYPE_30);
        return;
    }
    const bool bEnchantOpen = g_NInterfaceResource.GetInterface(NIF_ENCHANT) != NULL;

    if ( CGWnd* pQuestReward = GetChildById(WND_QUEST_REWARD) )
    {
        if ( static_cast<CIFQuestReward*>(pQuestReward)->IsOpen() )
            static_cast<CIFWnd*>(GetChildById(WND_QUEST_REWARD))->CloseWindow();   // slot 43
        return;
    }

    CIFWnd* pGameGuide = m_windows.FindValueByKey(WND_GAME_GUIDE, true);
    if ( pGameGuide && pGameGuide->IsVisible() )
    {
        pGameGuide->CloseWindow();
        OnWndToggled(m_windows.FindValueByKey(WND_SYSTEM_MENU, true));
        return;
    }
    if ( g_NInterfaceResource.GetInterface(NIF_WORLD_MAP)->IsVisible() )
    {
        g_NInterfaceResource.GetInterface(NIF_WORLD_MAP)->SetVisible(0);
        OnWndToggled(g_NInterfaceResource.GetInterface(NIF_WORLD_MAP));   // the twin 0x79AB80
        return;
    }
    if ( CIFWnd* pWnd = m_windows.FindValueByKey(WND_SKILL_WITHDRAWAL, true) )
    {
        pWnd->CloseWindow();
        return;
    }
    if ( CIFWnd* pWnd = m_windows.FindValueByKey(WND_NEW_ITEM_MALL, true) )
    {
        pWnd->CloseWindow();
        return;
    }
    if ( m_by7B4 )
    {
        static_cast<CIF_NPCWindow*>(m_windows.FindValueByKey(WND_NPC, true))->HideStorageWindows();
        m_windows.FindValueByKey(WND_STORAGE, true)->CloseWindow();
        return;
    }
    if ( CIFWnd* pWnd = m_windows.FindValueByKey(WND_GUILD_STORAGE, true) )
    {
        pWnd->CloseWindow();
        return;
    }
    if ( m_pWnd30->IsVisible() )
    {
        static_cast<CIFWnd*>(m_pWnd30)->CloseWindow();
        // The original clears the local player's dungeon entry (+0x20FF dword and +0x2103 word).
        SDungeonEntry& entry = g_pLocalPlayer->m_aDungeon[0];
        entry.byUnknown0 = 0;
        entry.dwUnknown1 = 0;
        entry.byUnknown5 = 0;
        return;
    }

    CIFWnd* pTop = NULL;
    CIFWnd* pStall = m_windows.FindValueByKey(WND_STALL, true);
    if ( pStall && pStall->IsVisible() )
        pTop = m_windows.FindValueByKey(WND_STALL, true);
    else if ( m_windows.FindValueByKey(WND_EXCHANGE, true)->IsVisible() )
        pTop = m_windows.FindValueByKey(WND_EXCHANGE, true);
    else if ( m_windows.FindValueByKey(WND_23, true)->IsVisible() )
        pTop = m_windows.FindValueByKey(WND_23, true);
    if ( pTop )
    {
        pTop->CloseWindow();
        return;
    }

    if ( bEnchantOpen )
    {
        ToggleEnchantWnd(0);
        return;
    }
    if ( m_pMainPopupWnd->IsVisible() )
    {
        m_pMainPopupWnd->SetVisible(0);
        OnWndToggled(m_pMainPopupWnd);
        return;
    }
    if ( IsWndVisible(WND_COS) )
    {
        ToggleCOSWnd(0, 0, 0);
        return;
    }
    if ( m_windows.FindValueByKey(WND_COMPOSITE_ITEM, true) )
    {
        ToggleCompositeItemWnd(0, 0);
        return;
    }
    if ( g_NInterfaceResource.GetInterface(NIF_STALL_NETWORK) )
    {
        ToggleStallNetworkWnd(0);
        return;
    }
    if ( m_windows.FindValueByKey(WND_PARTY_MATCH, true) )
    {
        TogglePartyMatchWnd(0);
        return;
    }
    if ( m_windows.FindValueByKey(WND_MENTOR_MATCH, true) )
    {
        ToggleMentorMatchWnd(0);
        return;
    }
    if ( g_NInterfaceResource.GetInterface(NIF_189) )
    {
        g_NInterfaceResource.GetInterface(NIF_189)->CloseWindow();   // slot 43
        return;
    }
    if ( g_NInterfaceResource.GetInterface(NIF_QUEST_RE) )
    {
        g_NInterfaceResource.GetInterface(NIF_QUEST_RE)->CloseWindow();
        return;
    }
    SetBaseValue(CURSOR_SYSTEM_MENU);
    m_windows.FindValueByKey(WND_SYSTEM_MENU, true)->SetVisible(1);
    OnWndToggled(m_windows.FindValueByKey(WND_SYSTEM_MENU, true));
}

// 0x79E620
void CGInterface::SaveWindowPositions()
{
    char szPath[512];
    sprintf_s(szPath, sizeof(szPath), "%s\\Setting\\wndpos.dat", g_pMainFrame->m_szProgramDir);
    FILE* pFile = NULL;
    fopen_s(&pFile, szPath, "wb+");
    if (!pFile)
        return;

    DWORD dwVersion = WNDPOS_FILE_VERSION;
    fwrite(&dwVersion, sizeof(dwVersion), 1, pFile);
    DWORD dwCount = _countof(s_anSavedWndIds);   // the dword LoadWindowPositions skips
    fwrite(&dwCount, sizeof(dwCount), 1, pFile);
    int nWidth = GetCurrentDisplayConfig()->nScreenWidth;
    int nHeight = GetCurrentDisplayConfig()->nScreenHeight;
    fwrite(&nWidth, sizeof(nWidth), 1, pFile);
    fwrite(&nHeight, sizeof(nHeight), 1, pFile);

    for (int i = 0; i < _countof(s_anSavedWndIds); ++i)
    {
        POINT pt = { 0, 0 };
        if (CIFWnd* pWnd = m_windows.FindValueByKey(s_anSavedWndIds[i], true))
            pWnd->GetPosition(&pt);
        else
            GetSavedWndPosition(s_anSavedWndIds[i], &pt, TRUE);
        fwrite(&pt.x, sizeof(pt.x), 1, pFile);
        fwrite(&pt.y, sizeof(pt.y), 1, pFile);
    }
    fclose(pFile);
}

// =====================================================================================================
// The input / packet paths (InterfaceNetwork of the original)
// =====================================================================================================


namespace
{
    // The opcodes of the requests below.
    const WORD kOpPetInventoryAction  = 0x703E;
    const WORD kOpPetInventoryDrop    = 0x703F;
    const WORD kOpSelectObject        = 0x7045;
    const WORD kOpNameEffects         = 0x7402;
    const WORD kOpNpcClose            = 0x704B;
    const WORD kOpUseItem             = 0x704C;
    const WORD kOpChat                = 0x7025;
    const WORD kOpPlayerAction        = 0x7074;
    const WORD kOpTargetRequest       = 0x70B3;
    const WORD kOpCosAction           = 0x70C5;
    const WORD kOpItemBuyBack         = 0x7168;

    // The inventory slot numbers of the item requests start after the 13 equipment slots.
    const int  kInventoryArea         = 70;
    const BYTE kEquipmentSlotCount    = 13;

    // CICMonster's custom flag: the character can be attacked.
    const BYTE kCustomFlagAttackable  = 5;

    // The chat lines: at most 100 characters; the sequence numbers run 0..250.
    const size_t kMaxChatLength       = 100;
    const BYTE kMaxChatSequence       = 250;
}

// 0x78F4E0
void CGInterface::SendStatIncrease(int nWindowId, int nStat, int /*nUnused3*/, int /*nUnused4*/)
{
    const int  kPlayerInfoWindow = 75;
    const WORD kOpIncreaseStr    = 0x7050;
    const WORD kOpIncreaseInt    = 0x7051;
    if ( nWindowId != kPlayerInfoWindow )
        return;
    WORD wOpcode;
    if ( nStat == 1 )
        wOpcode = kOpIncreaseStr;
    else if ( nStat == 2 )
        wOpcode = kOpIncreaseInt;
    else
        return;
    if ( !BeginNetRequest(wOpcode, FALSE) )
        return;
    CMsgStreamBuffer msg(wOpcode);
    msg.BeginRead();
    SendNetMessage(&msg);
}

// 0x78F5F0
void CGInterface::SendSelectTargetPacket(DWORD dwTargetId)
{
    CGWnd* pNpcWnd = m_pWnd30;
    if ( pNpcWnd->IsVisible()
         && static_cast<CIF_NPCWindow*>(pNpcWnd)->GetNpcUniqueId() == dwTargetId )
    {
        SetActionFlag(0);
        return;
    }
    m_bSelectRequested = 1;
    if ( BeginNetRequest(kOpSelectObject, FALSE) )
    {
        CMsgStreamBuffer msg(kOpSelectObject);
        msg.BeginWrite();
        msg << dwTargetId;
        msg.BeginRead();
        SendNetMessage(&msg);
    }
}

// 0x78F700
void CGInterface::SendNameEffects(BYTE byNameEffects)
{
    if ( !BeginNetRequest(kOpNameEffects, FALSE) )
        return;
    CMsgStreamBuffer msg(kOpNameEffects);
    msg.BeginWrite();
    msg << byNameEffects;
    msg.BeginRead();
    SendNetMessage(&msg);
}

// 0x78FF60
void CGInterface::SelectTargetByKind(BYTE byKind, DWORD dwTargetId)
{
    if ( byKind == 0 )
        SendSelectTargetPacket(dwTargetId);
    else if ( byKind == 2 )
        g_InterfaceNetSender.SendOp70B3(dwTargetId);
}

// 0x78FC20
void CGInterface::SendNpcCloseRequest()
{
    if ( !CIGIDObject::GetGidObject(m_dwTalkNpcId) )
        return;
    if ( !BeginNetRequest(kOpNpcClose, FALSE) )
        return;
    CMsgStreamBuffer msg(kOpNpcClose);
    msg.BeginWrite();
    msg << m_dwTalkNpcId;
    msg.BeginRead();
    SendNetMessage(&msg);
}

// 0x78FCF0
void CGInterface::SendPetItemAction(int nAction, int nArea, BYTE bySlot)
{
    if ( nAction == 1 )
    {
        if ( nArea == kInventoryArea )
            bySlot += kEquipmentSlotCount;
        if ( !BeginNetRequest(kOpPetInventoryAction, FALSE) )
            return;
        CMsgStreamBuffer msg(kOpPetInventoryAction);
        msg.BeginWrite();
        BYTE byCommand = 1;
        msg << m_dwTalkNpcId << byCommand << bySlot;
        msg.BeginRead();
        SendNetMessage(&msg);
    }
    else if ( nAction == 2 )
    {
        if ( !BeginNetRequest(kOpPetInventoryAction, FALSE) )
            return;
        CMsgStreamBuffer msg(kOpPetInventoryAction);
        msg.BeginWrite();
        BYTE byCommand = 2;
        msg << m_dwTalkNpcId << byCommand;
        msg.BeginRead();
        SendNetMessage(&msg);
    }
    else if ( nAction == 3 )
    {
        if ( nArea == kInventoryArea )
            bySlot += kEquipmentSlotCount;
        if ( !BeginNetRequest(kOpPetInventoryDrop, FALSE) )
            return;
        CMsgStreamBuffer msg(kOpPetInventoryDrop);
        msg.BeginWrite();
        msg << m_dwTalkNpcId << bySlot;
        msg.BeginRead();
        SendNetMessage(&msg);
    }
}

// 0x78FF90
void CGInterface::SendItemBuyBack(BYTE byRestoreIndex)
{
    const DWORD dwNpcId = m_dwTalkNpcId;
    if ( !BeginNetRequest(kOpItemBuyBack, FALSE) )
        return;
    CMsgStreamBuffer msg(kOpItemBuyBack);
    msg.BeginWrite();
    msg << dwNpcId << byRestoreIndex;
    msg.BeginRead();
    SendNetMessage(&msg);
}

// 0x7901C0
char CGInterface::UseGlobalChatItem(int nSlot, LWString strMessage)
{
    CIFInventory* pInventory = GetMainPopup()->GetInventory();
    CSOItem* pItem = pInventory->GetItemAt(nSlot);
    if ( !pItem->m_bValid )
        return 0;

    SItemRecord* pRecord = pItem->GetRefObjData();
    if ( pRecord->Bionic() || pRecord->GetTID1() != 3 || pRecord->GetTID2() != 3
         || pRecord->GetTID3() != 3 || pRecord->GetTID4() != 5 )
        return 0;

    if ( BeginNetRequest(kOpUseItem, FALSE) )
    {
        CMsgStreamBuffer msg(kOpUseItem);
        msg.BeginWrite();
        BYTE bySlot = (BYTE)(nSlot + kEquipmentSlotCount);
        msg << bySlot << pItem->GetRefObjData()->wTypeBits << WideToLString(strMessage);
        msg.BeginRead();
        SendNetMessage(&msg);
    }
    return 1;
}

// 0x787BD0
void CGInterface::AddLock(BYTE byLock)
{
    // "Lock : %d" (the trace function of the original is empty)
    m_set4FC.insert(byLock);
}

// 0x787C10
void CGInterface::QueueChatMessage(SChatMessage* pMessage)
{
    // The original first looks the sequence number up (its result unused); insert keeps an entry still
    // pending under the same number.
    pMessage->bySequence = m_byChatSequence;
    m_mapPendingChats.insert(std::make_pair(pMessage->bySequence, *pMessage));
    if ( ++m_byChatSequence > kMaxChatSequence )
        m_byChatSequence = 0;
}

// 0x787DB0
SChatMessage CGInterface::TakePendingChat(BYTE /*byChatType*/, BYTE bySequence)
{
    SChatMessage chat;
    LMap<BYTE, SChatMessage>::Type::iterator it = m_mapPendingChats.find(bySequence);
    if ( it == m_mapPendingChats.end() )
    {
        chat.byChatType = 1;
    }
    else
    {
        chat.bySequence = it->second.bySequence;
        chat.byChatType = it->second.byChatType;
        chat.strReceiver.assign(it->second.strReceiver, 0, LWString::npos);
        chat.strMessage.assign(it->second.strMessage, 0, LWString::npos);
        m_mapPendingChats.erase(it);
    }
    return chat;
}

// 0x7907D0
void CGInterface::SendChatMessage(BYTE byChatType, const LWString& strMessage, const LWString* pstrReceiver)
{
    SChatMessage chat;
    chat.byChatType = byChatType;
    chat.strMessage.assign(strMessage, 0, LWString::npos);
    if ( pstrReceiver )
        chat.strReceiver.assign(*pstrReceiver, 0, LWString::npos);
    if ( chat.strMessage.size() > kMaxChatLength )
    {
        chat.strMessage.erase(kMaxChatLength);
        chat.strMessage[kMaxChatLength - 1] = L'\0';   // the 100th character is cleared, the size stays 100
    }

    switch ( byChatType )
    {
    case 1: case 3: case 4: case 5: case 6: case 11:
        QueueChatMessage(&chat);
        if ( BeginNetRequest(kOpChat, FALSE) )
        {
            CMsgStreamBuffer msg(kOpChat);
            msg.BeginWrite();
            msg << chat.byChatType << chat.bySequence;
            LString strText;
            WideToMulti(chat.strMessage.c_str(), &strText);
            msg.WriteString(strText.c_str());
            msg.BeginRead();
            SendNetMessage(&msg);
        }
        break;
    case 2:   // whisper: only with a receiver
        if ( !chat.strReceiver.empty() )
        {
            QueueChatMessage(&chat);
            if ( BeginNetRequest(kOpChat, FALSE) )
            {
                CMsgStreamBuffer msg(kOpChat);
                msg.BeginWrite();
                msg << chat.byChatType << chat.bySequence;
                msg << WideToLString(chat.strReceiver);
                LString strText;
                WideToMulti(chat.strMessage.c_str(), &strText);
                msg.WriteString(strText.c_str());
                msg.BeginRead();
                SendNetMessage(&msg);
            }
        }
        break;
    default:
        break;
    }
}

// 0x791D40
void CGInterface::AttackTarget(DWORD dwTargetId)
{
    if ( IsUiBlockingInput(0) )
        return;

    CIGIDObject* pTarget = CIGIDObject::GetGidObject(dwTargetId);
    if ( !pTarget )
    {
        SetActionFlag(0);
        return;
    }
    // a sitting player stands up first (state 6)
    if ( g_pLocalPlayer->m_wActiveStates & 0x40 )
    {
        g_pLocalPlayer->RequestSitToggle();
        return;
    }
    if ( !pTarget->IsKindOf(&g_CICharactorRuntimeClass) )
    {
        SetActionFlag(0);
        return;
    }

    CICharactor* pCharTarget = static_cast<CICharactor*>(pTarget);
    BYTE byCommand = 1;       // execute
    BYTE byAction = 1;        // attack
    BYTE byTargetType = 1;    // an entity
    if ( !pTarget->IsKindOf(&g_CICUserRuntimeClass)
         && pCharTarget->m_customFlags.find(kCustomFlagAttackable) == pCharTarget->m_customFlags.end() )
    {
        // not a user and not a monster: only an attackable structure or a guard is attacked
        if ( !pTarget->IsKindOf(&g_CICATStructRuntimeClass) && !pTarget->IsKindOf(&g_CICGuardRuntimeClass) )
        {
            SendSelectTargetPacket(dwTargetId);
            return;
        }
        if ( BeginNetRequest(kOpPlayerAction, FALSE) )
        {
            CMsgStreamBuffer msg(kOpPlayerAction);
            msg.BeginWrite();
            msg << byCommand << byAction << byTargetType << pTarget->m_dwGID;
            msg.BeginRead();
            SendNetMessage(&msg);
        }
        m_navDeadreckon.SetSendDelay();
        SetActionFlag(0);
        return;
    }

    if ( g_pLocalPlayer->m_bMovementFrozen )
    {
        // riding: the ridden COS attacks, when its record allows it
        CICharactor* pRide = g_pLocalPlayer->GetRideObject();
        if ( !pRide
             || !static_cast<SCharacterRecord*>(pRide->GetEffectiveReferenceData())->adwItemList[0] )
        {
            SetActionFlag(0);
            return;
        }
        if ( BeginNetRequest(kOpCosAction, FALSE) )
        {
            CMsgStreamBuffer msg(kOpCosAction);
            msg.BeginWrite();
            BYTE byCosAttack = 2;
            msg << pRide->m_dwGID << byCosAttack << pTarget->m_dwGID;
            msg.BeginRead();
            SendNetMessage(&msg);
        }
    }
    else
    {
        if ( g_pLocalPlayer->m_byVisibilityMode == 2 )
        {
            ShowSystemMessage(4, 12320, 0xFFDBC99B, 0, 1);
            return;
        }
        if ( BeginNetRequest(kOpPlayerAction, FALSE) )
        {
            CMsgStreamBuffer msg(kOpPlayerAction);
            msg.BeginWrite();
            msg << byCommand << byAction << byTargetType << pTarget->m_dwGID;
            msg.BeginRead();
            SendNetMessage(&msg);
        }
    }
    m_navDeadreckon.SetSendDelay();
}

// --- using an inventory item (request 0x704C) ---

// 0x00EEEB7C: the ITEM_ETC_AUTOMOB reference object id (CGame::LoadGameData publishes it).
extern DWORD g_dwAutoMobItemRefObjId;

namespace
{
    const WORD kOpItemOperation    = 0x7034;
    const WORD kOpClientError      = 0xB04C;   // the client-side error message {2, WORD text id}

    const int  kEquipmentArea      = 71;
    const int  kAvatarArea         = 78;
    const BYTE kItemOpUseSummon    = 42;       // SItemOperation::byOperation of a summon scroll


    // The param types (adwParamType[1]) of the TypeID3 3 / TypeID4 10 scrolls that cannot be stacked.
    const DWORD kParamTypeHwan     = 0x00706874;
    const DWORD kParamTypeSpeedUp  = 0x70646175;

    const DWORD kSystemMessageColor = 0xFFDBC99B;


    // Post the client error message wTextId (0xB04C) to the current process's handlers.
    void PostClientError(WORD wTextId)
    {
        CMsgStreamBuffer msg(kOpClientError);
        msg.BeginWrite();
        BYTE byType = 2;
        msg << byType << wTextId;
        msg.BeginRead();
        g_pMainFrame->m_pProcess->DispatchToHandlers(&msg);
    }

    // 0x778140 (inline): the value of window 16.
    DWORD GetWnd16Value(CGInterface* pInterface)
    {
        return static_cast<CIFTargetWindow*>(
            pInterface->m_windows.FindValueByKey(WND_EVENT_VALUE_16, true))->m_dwTargetId;
    }

    // Show the text of the text key pszKey as a system message of type nType.
    void ShowTextMessage(CGInterface* pInterface, int nType, const wchar_t* pszKey)
    {
        pInterface->ShowSystemMessageByType(nType, g_TextStringManager.GetText(pszKey)->c_str());
    }
}

// 0x796660
char CGInterface::SendUseItemPacket(int nSlot, int nTargetSlot, int nTargetArea)
{
    CIFInventory* pInventory = GetMainPopup()->GetInventory();
    CIFWnd* pEquipment = GetMainPopup()->GetEquipment();
    CSOItem* pItem = pInventory->GetItemAt(nSlot);
    if ( !pItem->m_bValid )
        return 0;

    const BOOL bHasTarget = nTargetSlot != -1;
    if ( g_dwAutoMobItemRefObjId == pItem->GetRefObjData()->dwID )
        return 0;

    BOOL bSendCosId = FALSE;    // the request carries the current COS
    BOOL bCrest = FALSE;        // the request carries the crest image (m_pCrestImage)
    SItemRecord* pRecord = pItem->GetRefObjData();
    const STypeID type(pRecord->wTypeBits);
    const BYTE byTid4 = type.GetTID4();
    CICPlayer* pPlayer = g_pLocalPlayer;

    if ( !type.IsTypeId_3_3_1or2()
         && static_cast<CIFDelayGaugeBoard*>(m_windows.FindValueByKey(WND_BUSY_40, true))->m_bCasting )
        return 1;

    // a summon scroll goes through the item operation request
    if ( type.IsTypeId_3_2_3_1() )
    {
        SItemOperation op;
        op.bySlotTo = (BYTE)(nSlot + kEquipmentSlotCount);    // operation 42 sends only the second slot
        op.byOperation = kItemOpUseSummon;
        if ( BeginNetRequest(kOpItemOperation, FALSE) )
        {
            CMsgStreamBuffer msg(kOpItemOperation);
            msg.BeginWrite();
            op.Serialize(&msg, 0);
            msg.BeginRead();
            SendNetMessage(&msg);
        }
        return 1;
    }

    const BOOL bPotion = type.IsTypeId_3_3_1or2();
    BOOL bCheckCure = TRUE;     // run the cure-pill cooldown checks (LABEL_22 of the original)
    if ( bPotion )
    {
        if ( type.IsTypeId_3_3_1() )
        {
            int nRemain;
            switch ( byTid4 )
            {
            case 1:
            case 2:
                if ( m_pItemReuseDelay->GetRemainTime(byTid4) )
                    return 1;
                break;
            case 3:
                if ( pRecord->dwCoolTimeParamId )
                    nRemain = pRecord->byCoolTime
                        ? m_pItemReuseDelay->GetGroupRemainTime(pRecord->byCoolTime)
                        : m_pItemReuseDelay->GetItemRemainTime(pItem->GetRefItemId());
                else
                    nRemain = m_pItemReuseDelay->GetRemainTime(3);
                if ( nRemain )
                    return 1;
                break;
            case 4:
            case 5:
            case 7:
                // the COS potions: kinds 4, 5, 6
                if ( m_pItemReuseDelay->GetRemainTime(byTid4 == 7 ? 6 : byTid4) )
                    return 1;
                bSendCosId = TRUE;
                break;
            case 6:
            {
                // a pet revival on the summon scroll in the inventory slot nTargetSlot
                if ( nTargetArea != kInventoryArea )
                {
                    ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USE_WRONGOBJECT");
                    return 0;
                }
                CSOItem* pScroll = pInventory->GetItemAt(nTargetSlot);
                if ( !STypeID(pScroll->GetRefObjData()->wTypeBits).IsTypeId_3_2_1() )
                {
                    ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USE_WRONGOBJECT");
                    return 0;
                }
                CCharacterData* pCosData = g_GlobalDataManager.FindCharacterDataOnDemand(pScroll->GetCosRefObjId());
                if ( pCosData )
                {
                    if ( !STypeID(pCosData->GetRecord()->wTypeBits).IsTypeId_1_2_3_3() )
                    {
                        ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USE_WRONGOBJECT");
                        return 0;
                    }
                    if ( pScroll->GetState() != 4 )
                    {
                        ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USEITEM");
                        return 0;
                    }
                }
                break;
            }
            case 9:
            {
                // the pet food: only while the pet is not full
                if ( m_pItemReuseDelay->GetRemainTime(7) )
                    return 1;
                CCOSDataMgr* pCosMgr = pPlayer->GetCosDataMgr();
                SCOSInfo* pCos = pCosMgr->FindCos(pCosMgr->m_dwCurrentCosId);
                float fHunger;
                if ( !pCos || pCos->byType != 3
                     || (fHunger = (float)(pCos->wHunger / 10000.0), 1 - (int)(fHunger * -100.0) < 100) )
                {
                    bSendCosId = TRUE;
                    break;
                }
                ShowSystemMessage(1, 6323, kSystemMessageColor, 0, 1);
                return 1;
            }
            default:
                break;
            }
        }
    }
    else
    {
        bCheckCure = FALSE;
        if ( pRecord->IsTypeId_3_3_3_2() )
        {
            if ( pItem->GetRefItemId() == g_dwAutoMobItemRefObjId && m_pItemReuseDelay->GetRemainTime(17) )
                return 1;
        }
        else if ( type.IsTypeId_3_3_13() )
        {
            switch ( byTid4 )
            {
            case 6:
                if ( pPlayer->m_wActiveStates & 1 )
                {
                    PostClientError(6279);
                    return 0;
                }
                break;
            case 7:
                if ( !(static_cast<CIFEquipment*>(pEquipment)->SumEquipmentRepairCost() + pInventory->SumRepairCost()) )
                {
                    PostClientError(6280);
                    return 0;
                }
                break;
            case 8:
                if ( nTargetArea == kEquipmentArea )
                {
                    PostClientError(6274);
                    return 0;
                }
                if ( nTargetArea != kInventoryArea )
                    return 0;
                if ( !STypeID(pInventory->GetItemAt(nTargetSlot)->GetRefObjData()->wTypeBits).IsArmor() )
                {
                    PostClientError(6276);
                    return 0;
                }
                break;
            case 9:
            {
                // the avatar remover: only on a character of another kind, with the avatar slots free
                const SCharacterRecord* pTargetRecord = static_cast<const SCharacterRecord*>(
                    g_GlobalDataManager.FindObjectRecordById(nTargetSlot));
                if ( pPlayer->m_pCharRecord->dwExt1C4 != pTargetRecord->dwExt1C4 )
                {
                    for ( int nEquip = 8; nEquip >= 0; --nEquip )
                    {
                        if ( pPlayer->GetEquipmentItem(nEquip) && (nEquip < 6 || nEquip == 8) )
                        {
                            PostClientError(6290);
                            return 0;
                        }
                    }
                    if ( pEquipment && !static_cast<CIFEquipment*>(pEquipment)->AreAvatarSlotsEmpty() )
                    {
                        PostClientError(6290);
                        return 0;
                    }
                }
                if ( !BeginNetRequest(kOpUseItem, FALSE) )
                    return 1;
                CMsgStreamBuffer msg(kOpUseItem);
                msg.BeginWrite();
                BYTE bySlot = (BYTE)(nSlot + kEquipmentSlotCount);
                BYTE byArea = (BYTE)nTargetArea;
                msg << bySlot << pRecord->wTypeBits << nTargetSlot << byArea;
                msg.BeginRead();
                SendNetMessage(&msg);
                return 1;
            }
            case 11:
                // the original only reads the target slot here
                break;
            case 12:
            {
                // a grown pet's item: only on a scroll of a TypeID4 4 COS
                if ( nTargetArea != kInventoryArea )
                {
                    ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USE_WRONGOBJECT");
                    return 0;
                }
                CSOItem* pScroll = pInventory->GetItemAt(nTargetSlot);
                CCharacterData* pCosData = NULL;
                if ( STypeID(pScroll->GetRefObjData()->wTypeBits).IsTypeId_3_2_1() )
                    pCosData = g_GlobalDataManager.FindCharacterDataOnDemand(pScroll->GetCosRefObjId());
                if ( !pCosData || !STypeID(pCosData->GetRecord()->wTypeBits).IsTypeId_1_2_3_4() )
                {
                    ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USE_WRONGOBJECT");
                    return 0;
                }
                break;
            }
            case 15:
            {
                // the pet skill items: the param flags select the COS kind they fit
                if ( nTargetArea != kInventoryArea )
                    break;
                CSOItem* pScroll = pInventory->GetItemAt(nTargetSlot);
                if ( !STypeID(pScroll->GetRefObjData()->wTypeBits).IsTypeId_3_2_1() )
                    break;
                CCharacterData* pCosData = g_GlobalDataManager.FindCharacterDataOnDemand(pScroll->GetCosRefObjId());
                if ( !pCosData )
                    break;
                const STypeID cosType(pCosData->GetRecord()->wTypeBits);
                if ( cosType.IsTypeId_1_2_3_3() && pRecord->IsTypeId_3_3_13_15() && (pRecord->adwParamType[5] & 1) )
                    break;
                if ( !cosType.IsTypeId_1_2_3_4() || !pRecord->IsTypeId_3_3_13_15() || !(pRecord->adwParamType[5] & 2) )
                {
                    ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USE_WRONGOBJECT");
                    return 0;
                }
                break;
            }
            case 16:
                // the avatar extension: only on an extendable avatar (TypeID3 14)
                if ( nTargetArea == kInventoryArea )
                {
                    if ( !STypeID(pInventory->GetItemAt(nTargetSlot)->GetRefObjData()->wTypeBits).IsTypeId_3_1_14() )
                    {
                        ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USE_WRONGOBJECT");
                        return 0;
                    }
                    pItem->SetCosRefObjId((DWORD)nTargetSlot);
                    break;
                }
                if ( nTargetArea == kAvatarArea )
                {
                    CSOItem* pAvatar = static_cast<CIFEquipment*>(pEquipment)->GetAvatarSlotItem(nTargetSlot);
                    if ( pAvatar && STypeID(pAvatar->GetRefObjData()->wTypeBits).IsTypeId_3_1_14() )
                    {
                        ShowTextMessage(this, 5, L"UIIT_MSG_NASRUN_WEAR_EXTENSION_ITEM_NOT_USE");
                        return 0;
                    }
                }
                ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USE_WRONGOBJECT");
                return 0;
            default:
                break;
            }
        }
        else if ( type.IsTypeId_3_3_12_2() )
        {
            bCrest = pRecord->strCodeName == L"ITEM_ETC_GUILD_CREST_USER"
                  || pRecord->strCodeName == L"ITEM_ETC_UNION_CREST_USER";
        }
        else
        {
            int nRemain = pRecord->byCoolTime
                ? m_pItemReuseDelay->GetGroupRemainTime(pRecord->byCoolTime)
                : m_pItemReuseDelay->GetItemRemainTime(pItem->GetRefItemId());
            if ( nRemain )
            {
                ShowSystemMessage(1, 6235, kSystemMessageColor, 0, 1);
                return 1;
            }
        }
    }

    // the cure pills (consumable TypeID3 2)
    if ( bCheckCure && type.IsTypeId_3_3_2() )
    {
        switch ( byTid4 )
        {
        case 1:
            if ( m_pItemReuseDelay->GetRemainTime(13) )
                return 1;
            break;
        case 6:
            if ( m_pItemReuseDelay->GetRemainTime(14) )
                return 1;
            break;
        case 7:
            if ( m_pItemReuseDelay->GetRemainTime(15) )
                return 1;
            bSendCosId = TRUE;
            break;
        }
    }

    // the scrolls whose effect does not stack (consumable TypeID3 3, TypeID4 10; 0x78E8B0)
    if ( type.IsItem() && type.GetTID2() == 3 && type.GetTID3() == 3 && byTid4 == 10 )
    {
        const DWORD dwParamType = pRecord->adwParamType[1];
        if ( dwParamType == kParamTypeHwan )
        {
            if ( pPlayer->m_byHwanCount == 5 )
            {
                ShowTextMessage(this, 0, L"UIIT_MSG_HWAN_FAIL_OVERLAP_1");
                return 0;
            }
        }
        else if ( dwParamType == kParamTypeSpeedUp )
        {
            const DWORD dwRefId = pRecord->dwID;
            CIFMagicStateBoard* pBoard = static_cast<CIFMagicStateBoard*>(m_windows.FindValueByKey(WND_MAGIC_STATE_22, true));
            if ( pBoard->HasState(10, dwRefId) )
            {
                ShowTextMessage(this, 0, L"UIIT_MSG_MOVE_SPEED_UP_FAIL_OVERLAP");
                return 0;
            }
        }
    }

    DWORD dwCosId = 0;
    if ( bSendCosId )
    {
        CCOSDataMgr* pCosMgr = pPlayer->GetCosDataMgr();
        SCOSInfo* pCos = pCosMgr->FindCos(pCosMgr->m_dwCurrentCosId);
        if ( !pCos )
        {
            ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USEITEM");
            return 1;
        }
        dwCosId = pCos->dwCosId;
        if ( pCos->byType == 2 || pCos->byType == 4 )
        {
            ShowTextMessage(this, 5, L"UIIT_MSG_COSPETERR_CANT_USE_WRONGOBJECT");
            return 0;
        }
    }

    if ( !BeginNetRequest(kOpUseItem, FALSE) )
        return 1;
    CMsgStreamBuffer msg(kOpUseItem);
    msg.BeginWrite();
    BYTE bySlot = (BYTE)(nSlot + kEquipmentSlotCount);
    if ( bHasTarget )
    {
        BYTE byTarget = (BYTE)(nTargetArea == kInventoryArea ? nTargetSlot + kEquipmentSlotCount : nTargetSlot);
        msg << bySlot << pRecord->wTypeBits << byTarget;
        // the teleport scroll on the world map: the chosen destination (0x78E870: TypeID3 3, TypeID4 3)
        if ( byTarget == 7 && type.IsItem() && type.GetTID2() == 3 && type.GetTID3() == 3 && byTid4 == 3 )
        {
            CNIFWorldMap* pWorldMap = static_cast<CNIFWorldMap*>(GetWorldMapWnd());
            if ( DWORD dwDestination = pWorldMap->GetDestinationSelection() )
                msg << dwDestination;
        }
    }
    else
    {
        msg << bySlot << pRecord->wTypeBits;
        if ( bSendCosId )
            msg << dwCosId;
        if ( bCrest )
        {
            BYTE abyCrest[0x100];
            memcpy(abyCrest, m_pCrestImage, sizeof(abyCrest));
            msg.WriteBytes(abyCrest, sizeof(abyCrest));     // 0x78F240
        }
        if ( type.IsTypeId_3_3_3() )
        {
            // the position scrolls send the fortress and the selection marker's place
            DWORD dwFortress = pPlayer->QuerySiegeFortress();
            switch ( byTid4 )
            {
            case 6:
            case 7:
            case 9:
                msg << dwFortress << m_pSelectionDecal->m_wRegionId
                    << m_pSelectionDecal->m_vLocalPos.x << m_pSelectionDecal->m_vLocalPos.y
                    << m_pSelectionDecal->m_vLocalPos.z;
                m_nTargetingContext = -1;
                SetTargetingMode(0);
                m_pSelectionDecal->m_bShown = FALSE;
                m_pSelectionDecal->m_dwTrackedGID = 0;
                break;
            case 8:
            {
                // The fortress preview object of the first highlight: its event zone's id is sent.
                CImitationObj* pTarget = static_cast<CImitationObj*>(
                    g_pEntityManager->FindEntity(m_listTargetHighlights.front()));
                if ( SEventZoneRecord* pEventZone = pTarget->m_pEventZone )
                {
                    DWORD dwTargetValue = pEventZone->dwID;
                    dwFortress = pPlayer->QuerySiegeFortress();
                    msg << dwFortress << dwTargetValue;
                }
                m_nTargetingContext = -1;
                break;
            }
            default:
                break;
            }
        }
        else if ( type.IsTypeId_3_3_6() )
        {
            if ( byTid4 == 2 )
                msg << GetWnd16Value(this);
        }
        else if ( bPotion && byTid4 == 10 )
        {
            msg << GetWnd16Value(this);
        }
    }
    msg.BeginRead();
    SendNetMessage(&msg);
    return 1;
}

// --- the simple message boxes ---

// 0x788270
CIFMessageBox* CGInterface::CreateSimpleMsgBox(CGWnd* pParent, LWString strText, LWString strTitleKey,
                                               BYTE byListButtons, CGWnd* pNotifyTarget)
{
    if ( !pParent )
        pParent = this;
    return CreateSimpleMsgBoxUnder(pParent, strText, strTitleKey, byListButtons, pNotifyTarget, 5781);
}

// 0x7884E0
CIFMessageBox* CGInterface::CreateSimpleMsgBoxEx(CGWnd* pParent, LWString strText, LWString strTitleKey,
                                                 BYTE byListButtons, CGWnd* pNotifyTarget)
{
    return CreateSimpleMsgBoxUnder(pParent, strText, strTitleKey, byListButtons, pNotifyTarget, 5808);
}

CIFMessageBox* CGInterface::CreateSimpleMsgBoxUnder(CGWnd* pParent, LWString strText, LWString strTitleKey,
                                                    BYTE byListButtons, CGWnd* pNotifyTarget, int nAssertLine)
{
    const int  kSimpleBoxControlBase = 10000;
    const BYTE kLayoutTextDialog = 9;
    RECT rcBox = { 0, 0, 280, 144 };    // {x, y, cx, cy}
    CIFMessageBox* pBox = static_cast<CIFMessageBox*>(CGWnd::CreateWnd(pParent, &g_CIFMessageBoxRuntimeClass,
        &rcBox, m_dwLastSimpleMsgBoxId + kSimpleBoxControlBase, 0));
    if ( !pBox )
        return NULL;

    ++m_dwLastSimpleMsgBoxId;
    pBox->SwitchBoxType(kLayoutTextDialog);
    pBox->ConfigureTextDialog(strText, strTitleKey, byListButtons, 360, 151);
    pBox->SetVisible(1);
    pBox->SetNotifyTarget(pNotifyTarget ? pNotifyTarget : pParent);
    pBox->m_dwPayloadWndId = m_dwLastSimpleMsgBoxId;
    CenterWndOnScreen(pBox, 0);
    if ( m_mapSimpleMsgBox.find(m_dwLastSimpleMsgBoxId) != m_mapSimpleMsgBox.end()
         && !BSAssertDialog(nAssertLine, s_szSourceFile,
                            "m_mapSimpleMsgBox.find(m_dwLastSimpleMsgBoxID) == m_mapSimpleMsgBox.end()") )
        __debugbreak();
    m_mapSimpleMsgBox.insert(std::make_pair(m_dwLastSimpleMsgBoxId, static_cast<CGWnd*>(pBox)));
    return pBox;
}

// --- moving an item between two slots (request 0x7034) ---


namespace
{
    // The slot areas of the item moves (the original's window ids; 71 / 78 are kEquipmentArea /
    // kAvatarArea above).
    const int kAreaGround        = 0;
    const int kAreaNpcShop       = 15;
    const int kAreaStorage       = 19;
    const int kAreaExchange      = 26;
    const int kAreaStall         = 33;
    const int kAreaInventory     = 70;
    const int kAreaCos           = 122;
    const int kAreaGuildStorage  = 145;

    const int kStorageTabSlots   = 30;     // a storage tab holds 30 slots
    const int kShopTabSlots      = 240;    // a shop slot is packed as tab * 240 + slot

    const BYTE kCosTypeTrade     = 1;      // SCOSInfo::byType of a COS that can sell to an NPC
    const BYTE kCosTypePet       = 2;      // SCOSInfo::byType of a pet that trades with the inventory

    // The payment devices that turn a shop purchase into a mall purchase (operation 43), in the
    // original's test order.
    const int kMallDevices[] = { 6, 7, 8, 10, 9 };
}

// 0x7950B0
void CGInterface::SendItemMovePacket(int nSrcArea, int nSrcSlot, int nDstArea, int nDstSlot, int nQuantity,
                                     int /*nUnused*/)
{
    // The windows that lock the item slots.
    if ( m_windows.FindValueByKey(WND_EXCHANGE, true)->IsVisible()
         && (nSrcArea == kEquipmentArea || nDstArea == kEquipmentArea) )
    {
        CIFSlotWithHelp::ResetAllSlotAlpha();
        return;
    }
    if ( CIFWnd* pStall = m_windows.FindValueByKey(WND_STALL, true) )
    {
        if ( pStall->IsVisible() && (nDstArea == kEquipmentArea || nSrcArea != kAreaStall) )
        {
            CIFSlotWithHelp::ResetAllSlotAlpha();
            return;
        }
    }
    CGWnd* apLockingWnds[] =
    {
        g_NInterfaceResource.GetInterface(NIF_ENCHANT),              // 0x799580
        m_windows.FindValueByKey(WND_GHACHA, true),                  // 0x799660
        m_windows.FindValueByKey(WND_GRANT_MAGIC_ATTRIBUTE, true),   // 0x7998C0
    };
    for ( int i = 0; i < 3; ++i )
    {
        if ( apLockingWnds[i] && apLockingWnds[i]->IsVisible() )
        {
            CIFSlotWithHelp::ResetAllSlotAlpha();
            return;
        }
    }
    if ( (nSrcArea == nDstArea && nSrcSlot == nDstSlot)
         || CIFSlotWithHelp::IsItemOperationLocked()
         || g_NInterfaceResource.GetInterface(NIF_OPEN_MARKET_WND)->IsVisible() )
    {
        CIFSlotWithHelp::ResetAllSlotAlpha();
        return;
    }

    CIFInventory* pInventory = GetMainPopup()->GetInventory();
    const BYTE kInv = kEquipmentSlotCount;      // inventory slot numbers follow the equipment slots

    SItemOperation op;
    BOOL bSend = FALSE;         // the paths of the original that reach the request
    BOOL bPending = TRUE;       // SetItemMovePending(1) first (not for the avatar move)
    switch ( nSrcArea )
    {
    case kAreaNpcShop:
        if ( nDstArea == kAreaInventory )
        {
            op.by002 = (BYTE)(nSrcSlot / kShopTabSlots);
            op.bySlotFrom = (BYTE)(nSrcSlot % kShopTabSlots);
            op.wQuantity = (WORD)nQuantity;
            CSOPackageItem* pPackage = static_cast<CIFInventory*>(pInventory)->m_pPurchasePackage;
            if ( !pPackage )
                break;
            op.byOperation = 8;
            for ( int i = 0; i < 5; ++i )
            {
                const SPackagePaymentData payment = pPackage->GetPackage()->GetPaymentData();
                if ( payment.HasDevice(kMallDevices[i]) )
                {
                    op.byOperation = 43;
                    break;
                }
            }
            op.dwObjectId = m_dwTalkNpcId;
            op.by010 = 0;
            bSend = TRUE;
        }
        else if ( nDstArea == kAreaCos )
        {
            op.wQuantity = (WORD)nQuantity;
            op.bySlotFrom = (BYTE)(nSrcSlot % kShopTabSlots);
            op.by002 = (BYTE)(nSrcSlot / kShopTabSlots);
            op.byOperation = 0x13;
            op.dwObjectId = m_dwTalkNpcId;
            op.by010 = 0;
            bSend = TRUE;
        }
        break;

    case kAreaStorage:
    {
        CIFWnd* pStorage = m_windows.FindValueByKey(WND_STORAGE, true);
        if ( nDstArea == kAreaStorage )
        {
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.bySlotTo = (BYTE)nDstSlot;
            op.byOperation = 1;
        }
        else if ( nDstArea == kAreaInventory && nDstSlot < pInventory->GetItemListSize() )
        {
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.bySlotTo = (BYTE)(nDstSlot + kInv);
            op.byOperation = 3;
        }
        else
            break;
        op.dwObjectId = m_dwTalkNpcId;
        op.wQuantity = (WORD)static_cast<CIFStorageRoom*>(pStorage)->GetItem(nSrcSlot / kStorageTabSlots,
                                                     nSrcSlot % kStorageTabSlots)->GetOverlapCount();
        bSend = TRUE;
        break;
    }

    case kAreaExchange:
        if ( nDstArea == kAreaInventory )
        {
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.byOperation = 5;
            bSend = TRUE;
        }
        break;

    case kAreaInventory:
        switch ( nDstArea )
        {
        case kAreaGround:
            pInventory->GetItemAt(nSrcSlot);        // read but unused by the original
            op.bySlotFrom = (BYTE)(nSrcSlot + kInv);
            op.byOperation = 7;
            bSend = TRUE;
            break;
        case kAreaNpcShop:
            op.bySlotFrom = (BYTE)(nSrcSlot + kInv);
            op.wQuantity = (WORD)nQuantity;
            op.byOperation = 9;
            op.dwObjectId = m_dwTalkNpcId;
            bSend = TRUE;
            break;
        case kAreaStorage:
            op.bySlotFrom = (BYTE)(nSrcSlot + kInv);
            op.bySlotTo = (BYTE)static_cast<CIFStorageRoom*>(m_windows.FindValueByKey(WND_STORAGE, true))
                              ->FindEmptySlotNear(nDstSlot);
            op.byOperation = 2;
            op.dwObjectId = m_dwTalkNpcId;
            bSend = TRUE;
            break;
        case kAreaExchange:
            op.bySlotFrom = (BYTE)(nSrcSlot + kInv);
            op.wQuantity = (WORD)nQuantity;
            op.byOperation = 4;
            bSend = TRUE;
            break;
        case kAreaInventory:
        {
            const int nInventorySize = pInventory->GetItemListSize();
            if ( nSrcSlot >= nInventorySize || nDstSlot >= nInventorySize )
                break;
            CSOItem* pSource = pInventory->GetItemAt(nSrcSlot);
            op.bySlotFrom = (BYTE)(nSrcSlot + kInv);
            op.bySlotTo = (BYTE)(nDstSlot + kInv);
            op.byOperation = 0;
            CSOItem* pTarget = pInventory->GetItemAt(nDstSlot);
            SItemRecord* pSourceRec = pSource->GetRefObjData();
            // two summon scrolls of the same kind (param 9) merge (operation 39)
            if ( pTarget->IsValid() )
            {
                SItemRecord* pTargetRec = pTarget->GetRefObjData();
                if ( STypeID(pTargetRec->wTypeBits).IsTypeId_3_2_3_1()
                     && pTargetRec->adwParamType[9] == pSourceRec->adwParamType[9] )
                    op.byOperation = 39;
            }
            if ( nQuantity == -1 )
            {
                SItemRecord* pRec = pSource->GetRefObjData();
                if ( pRec->IsEquipment() || STypeID(pRec->wTypeBits).IsCosItem() )
                    op.wQuantity = 1;
                else if ( STypeID(pRec->wTypeBits).IsExpendable() )
                    op.wQuantity = (WORD)pSource->GetOverlapCount();
            }
            else
            {
                // a summon scroll moved onto an empty slot splits (operation 40)
                if ( STypeID(pSourceRec->wTypeBits).IsTypeId_3_2_3_1() && !pTarget->IsValid() )
                    op.byOperation = 40;
                op.wQuantity = (WORD)nQuantity;
            }
            SetItemMovePending(1);
            bPending = FALSE;
            // a flagged 3/3/13/15 stack is not moved onto a stack of the same item
            SItemRecord* pRec = pSource->GetRefObjData();
            if ( !pRec->IsTypeId_3_3_13_15() || !(pRec->adwParamType[5] & 2)
                 || pInventory->GetItemAt(nDstSlot)->GetRefItemId() != pSource->GetRefItemId() )
                bSend = TRUE;
            break;
        }
        case kEquipmentArea:
            op.bySlotTo = (BYTE)nDstSlot;
            op.bySlotFrom = (BYTE)(nSrcSlot + kInv);
            op.byOperation = 0;
            bSend = TRUE;
            break;
        case kAvatarArea:
            op.bySlotFrom = (BYTE)(nSrcSlot + kInv);
            op.bySlotTo = (BYTE)nDstSlot;
            op.byOperation = 36;
            bPending = FALSE;
            bSend = TRUE;
            break;
        case kAreaCos:
        {
            CIFWnd* pCosWnd = m_windows.FindValueByKey(WND_COS, true);
            if ( !g_pLocalPlayer || !pCosWnd || !static_cast<CIFCOS*>(pCosWnd)->GetInventoryWnd() )
                break;
            DWORD dwOpenCosId = 0;
            dwOpenCosId = *static_cast<CIFCOS*>(pCosWnd)->GetCosId(&dwOpenCosId);
            SCOSInfo* pCos = g_pLocalPlayer->GetCosDataMgr()->FindCos(dwOpenCosId);
            if ( !pCos )
                break;
            const int nCosSlot = pCos->FindEmptySlotNear(nDstSlot);
            if ( nCosSlot < 0 || nCosSlot >= (int)pCos->dwItemCount )
                break;
            op.bySlotFrom = (BYTE)(nSrcSlot + kInv);
            op.bySlotTo = (BYTE)nCosSlot;
            op.byOperation = 27;
            op.dwObjectId = pCos->dwCosId;
            bSend = TRUE;
            break;
        }
        case kAreaGuildStorage:
        {
            CIFWnd* pGuildStorage = m_windows.FindValueByKey(WND_GUILD_STORAGE, true);
            if ( !pGuildStorage )
            {
                CIFSlotWithHelp::ResetAllSlotAlpha();
                break;
            }
            op.bySlotFrom = (BYTE)(nSrcSlot + kInv);
            op.bySlotTo = (BYTE)static_cast<CIFStorageRoom*>(pGuildStorage)->FindEmptySlotNear(nDstSlot);
            op.byOperation = 30;
            op.dwObjectId = m_dwTalkNpcId;
            bSend = TRUE;
            break;
        }
        default:
            break;
        }
        break;

    case kEquipmentArea:
        if ( nDstArea == kAreaGround )
        {
            op.wQuantity = (WORD)nQuantity;
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.byOperation = 7;
            bSend = TRUE;
        }
        else if ( nDstArea == kAreaInventory )
        {
            if ( nDstSlot < pInventory->GetItemListSize() )
            {
                op.bySlotFrom = (BYTE)nSrcSlot;
                op.bySlotTo = (BYTE)(nDstSlot + kInv);
                op.byOperation = 0;
                bSend = TRUE;
            }
        }
        else if ( nDstArea == kEquipmentArea )
        {
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.bySlotTo = (BYTE)nDstSlot;
            op.byOperation = 0;
            bSend = TRUE;
        }
        break;

    case kAvatarArea:
        if ( nDstArea == kAreaInventory )
        {
            const int nInventorySize = pInventory->GetItemListSize();
            GetMainPopup()->GetEquipment();          // read but unused by the original
            if ( nSrcSlot < nInventorySize && nDstSlot < nInventorySize )
            {
                op.bySlotFrom = (BYTE)nSrcSlot;
                op.bySlotTo = (BYTE)(nDstSlot + kInv);
                op.byOperation = 35;
                bSend = TRUE;
            }
        }
        break;

    case kAreaCos:
    {
        // the summoned COS of the local player (CCOSDataMgr +0x10, 0x99DE40)
        const DWORD dwCosId = g_pLocalPlayer->GetCosDataMgr()->m_dwCurrentCosId;
        SCOSInfo* pCos = g_pLocalPlayer->GetCosDataMgr()->FindCos(dwCosId);
        switch ( nDstArea )
        {
        case kAreaGround:
            if ( !pCos )
                break;
            op.dwObjectId = dwCosId;
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.byOperation = 0x12;
            bSend = TRUE;
            break;
        case kAreaNpcShop:
            if ( !pCos || pCos->byType != kCosTypeTrade )
                break;
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.wQuantity = (WORD)nQuantity;
            op.byOperation = 0x14;
            op.dwObjectId = m_dwTalkNpcId;
            op.dwCosId = dwCosId;
            bSend = TRUE;
            break;
        case kAreaInventory:
            if ( nDstSlot >= pInventory->GetItemListSize() || !pCos || pCos->byType != kCosTypePet )
                break;
            op.dwObjectId = dwCosId;
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.bySlotTo = (BYTE)(nDstSlot + kInv);
            op.byOperation = 26;
            bSend = TRUE;
            break;
        case kAreaCos:
        {
            if ( !pCos )
                break;
            CSOItem* pItem = pCos->GetInventorySlotByIndex(nSrcSlot);
            op.dwCosId = dwCosId;
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.bySlotTo = (BYTE)nDstSlot;
            op.wQuantity = (WORD)(nQuantity == -1 ? pItem->GetOverlapCount() : nQuantity);
            op.byOperation = 0x10;
            bSend = TRUE;
            break;
        }
        default:
            break;
        }
        break;
    }

    case kAreaGuildStorage:
    {
        CIFWnd* pGuildStorage = m_windows.FindValueByKey(WND_GUILD_STORAGE, true);
        if ( nDstArea == kAreaInventory && nDstSlot < pInventory->GetItemListSize() )
        {
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.bySlotTo = (BYTE)(nDstSlot + kInv);
            op.byOperation = 31;
        }
        else if ( nDstArea == kAreaGuildStorage )
        {
            op.bySlotFrom = (BYTE)nSrcSlot;
            op.bySlotTo = (BYTE)nDstSlot;
            op.byOperation = 29;
        }
        else
            break;
        op.dwObjectId = m_dwTalkNpcId;
        op.wQuantity = (WORD)static_cast<CIFStorageRoom*>(pGuildStorage)->GetItem(nSrcSlot / kStorageTabSlots,
                                                     nSrcSlot % kStorageTabSlots)->GetOverlapCount();
        bSend = TRUE;
        break;
    }

    default:
        break;
    }

    if ( !bSend )
        return;
    if ( bPending )
        SetItemMovePending(1);
    if ( BeginNetRequest(kOpItemOperation, FALSE) )
    {
        CMsgStreamBuffer msg(kOpItemOperation);
        msg.BeginWrite();
        op.Serialize(&msg, 0);
        msg.BeginRead();
        SendNetMessage(&msg);
    }
}

// --- the follow camera ---

// 0x78DC50
void CGInterface::UpdateFollowCamera()
{
    if ( m_bCameraFlag3CD || m_bCameraFlag3CE )
        return;

    CICPlayer* pPlayer = g_pLocalPlayer;
    CICharactor* pRide = pPlayer->GetRideObject();
    float fX, fZ, fBaseHeight;
    if ( pRide )
    {
        fZ = pRide->m_vWorldPos.z;
        fX = pRide->m_vWorldPos.x;
        fBaseHeight = (float)(pRide->m_fModelHeight + pRide->m_vWorldPos.y - 13.0);
    }
    else
    {
        fZ = pPlayer->m_vWorldPos.z;
        fX = pPlayer->m_vWorldPos.x;
        float afModelPos[3];
        fBaseHeight = pPlayer->m_pAnimation->m_pAnim->GetPosition(afModelPos)[1];
    }

    SGFXCamera& camera = g_pMainFrame->m_Camera;
    if ( m_nCameraMode == 1 )
        camera.fYaw = (float)(1.570000052452087 - pPlayer->m_fYaw + 1.570796370506287);

    if ( camera.fPitch < 0.0f )
    {
        // a low camera: the zoom is limited to 40 .. 150 by the pitch
        double fLimit = (1.0 - sin(1.570796370506287 * ((0.0 - camera.fPitch) / 0.8999999761581421))) * 110.0 + 40.0;
        float fZoom = (float)fLimit;
        if ( m_fCameraZoom < fLimit && m_fCameraDistance < fZoom )
            fZoom = m_fCameraDistance;
        m_fCameraZoom = fZoom;
    }
    else if ( m_bWheelEnabled && m_fCameraDistance > m_fCameraZoom )
    {
        m_fCameraZoom = m_fCameraDistance;
    }

    float fModelHeight = pPlayer->m_fModelHeight;
    float fEyeHeight = pRide ? (float)(fModelHeight * 0.25) : (float)(fModelHeight - 3.799999952316284);
    float fZoom = m_by3F4 ? m_f3F8 : m_fCameraZoom;
    float fLift = (float)((14.19999980926514 - fEyeHeight) / 140.0 * (fZoom - 150.0) + 14.19999980926514);
    camera.vLookAt.x = m_f418 + fX;
    camera.vLookAt.y = m_f41C + fLift + fBaseHeight;
    camera.vLookAt.z = fZ;
    camera.fDistance = m_by3F4 ? m_f3F8 : m_fCameraZoom;

    m_afFollowLookAt[0] = camera.vLookAt.x;
    m_afFollowLookAt[1] = camera.vLookAt.y;
    m_afFollowLookAt[2] = camera.vLookAt.z;
    m_afFollowAngles[0] = camera.fPitch;
    m_afFollowAngles[1] = camera.fYaw;
    m_afFollowAngles[2] = camera.fRoll;
    m_afFollowAngles[3] = camera.fDistance;
}

// --- the mouse paths: double click, object interaction, the NPC trade windows ---

namespace
{
    const int   kNpcKindStorage       = 5;       // ToggleNpcTradeWnd: the storage keeper
    const BYTE  kTalkOptionPetTrade   = 12;      // m_set4FC: the NPC trades with the trade COS
    const BYTE  kTalkOptionShop       = 1;       // m_set4FC: the NPC sells (the inventory opens beside)
    const BYTE  kCosTypeTradeCos      = 1;       // CIFCOSManager::SelectCOSByType
    const int   CURSOR_NPC_TRADE      = 149;
    const BYTE  kLevelPvpFree         = 20;      // below it a player without a PVP cape cannot attack players
    const int   TEXT_PVP_LEVEL        = 12310;
    const int   TEXT_COS_NOT_ATTACKABLE = 12323;
    const int   SYSMSG_TYPE_ATTACK    = 4;
    const DWORD SYSMSG_ATTACK_COLOR   = 0xFFDBC99B;
    const int   kMagicStateTradeMode  = 6;       // CIFMagicStateBoard: the trade (job) state
    const int   kSimpleMsgBoxTradeShop = 6;      // the simple_msgbox_type of the trade-shop warning
    const DWORD kActionFlagTimeout    = 20000;   // IsActionLocked drops the action flag after 20 s

    // GetGuildRelationshipCode: the relations that may be attacked in a fortress war.
    const int   kRelationOnlyTarget   = 0xCA;
    const int   kRelationOther        = 0xCC;


    // The local player wears a PVP cape (GetPvpCape not 0xFF / 0).
    bool LocalPlayerHasPvpCape()
    {
        const BYTE byCape = g_pLocalPlayer->GetPvpCape();
        return byCape != 0xFF && byCape != 0;
    }
}

// 0x77C9B0
BOOL CGInterface::IsActionLocked()
{
    if ( IsUiBlockingInput(0) )
        return TRUE;
    if ( GetTickCount() - m_dw4F4 > kActionFlagTimeout )
        m_by4F8 = 0;
    return m_by620 >= 2;
}

// 0x792190
void CGInterface::HandleDoubleClick(const MSG* pMsg)
{
    CIGIDObject* pObject = PickObjectAtScreenPosition(pMsg->pt.x, pMsg->pt.y, 0);
    if ( !pObject )
        return;
    const DWORD dwId = pObject->m_dwGID;

    if ( pObject->IsKindOf(&g_CICUserRuntimeClass) && pObject != g_pLocalPlayer )
    {
        const int bForce = GetKeyState(VK_MENU) & 0x8000;
        if ( g_charDependentData.HasPartyMemberNamed(pObject->m_strName) )
            return;
        if ( !static_cast<CICharactor*>(pObject)->CanAttack(bForce) )
            return;
        if ( !LocalPlayerHasPvpCape() && g_pLocalPlayer->m_byLevel < kLevelPvpFree )
            return;
        SendSelectTargetPacket(dwId);
    }
    else if ( pObject->IsKindOf(&g_CICCosRuntimeClass) )
    {
        if ( g_pLocalPlayer->GetCosDataMgr()->FindCos(dwId) )
            return;   // an own COS
        const int bForce = GetKeyState(VK_MENU) & 0x8000;
        if ( static_cast<CICCos*>(pObject)->IsOwnerPartyMember() )
            return;
        if ( !static_cast<CICharactor*>(pObject)->CanAttack(bForce) )
            return;
        if ( !LocalPlayerHasPvpCape() && g_pLocalPlayer->m_byLevel < kLevelPvpFree )
            return;
    }
    else if ( !pObject->IsKindOf(&g_CICMonsterRuntimeClass) )
    {
        return;
    }
    else if ( pObject->IsKindOf(&g_CICMonsterNPCRuntimeClass)
              && !static_cast<CICMonster*>(pObject)->IsSelectableForLocalJob() )
    {
        return;
    }

    if ( !IsActionLocked() )
    {
        SetActionFlag(1);
        AttackTarget(dwId);
    }
}

// 0x792F00
char CGInterface::HandleObjectInteraction(CIGIDObject* pObject)
{
    char bSelected = 0;
    const int bCtrl = GetKeyState(VK_CONTROL) & 0x8000;
    GetKeyState(VK_SHIFT);
    const int bAlt = GetKeyState(VK_MENU) & 0x8000;
    const DWORD dwId = pObject->m_dwGID;

    if ( pObject->IsKindOf(&g_CICUserRuntimeClass) && pObject != g_pLocalPlayer
         && (dwId == m_dwSelectedObjectId || bAlt) )
    {
        if ( !static_cast<CICharactor*>(pObject)->CanAttack(bAlt) )
            return 0;
        if ( g_charDependentData.HasPartyMemberNamed(pObject->m_strName) )
        {
            // A party member only in a fortress war, by the relation of its guild. The original tests
            // the party membership a second time, so this path never attacks.
            if ( !g_GlobalDataManager.IsFortressWarActive(g_pLocalPlayer->QuerySiegeFortress())
                 || g_charDependentData.HasPartyMemberNamed(pObject->m_strName) )
                return 0;
            const int nRelation = g_charDependentData.GetGuildRelationshipCode(
                static_cast<CICUser*>(pObject)->GetGuild()->dwGuildId);
            if ( nRelation != kRelationOnlyTarget && nRelation != kRelationOther )
                return 0;
        }
        else if ( !LocalPlayerHasPvpCape() && g_pLocalPlayer->m_byLevel < kLevelPvpFree
                  && !g_charDependentData.HasHostileGuilds() )
        {
            ShowSystemMessage(SYSMSG_TYPE_ATTACK, TEXT_PVP_LEVEL, SYSMSG_ATTACK_COLOR, 0, 1);
            return 0;
        }
        SendSelectTargetPacket(dwId);
        if ( IsActionLocked() )
            return 0;
        SetActionFlag(1);
        AttackTarget(dwId);
        return 1;
    }

    if ( pObject->IsKindOf(&g_CICCosRuntimeClass) )
    {
        if ( g_pLocalPlayer->GetCosDataMgr()->FindCos(dwId) || (dwId != m_dwSelectedObjectId && !bAlt) )
            return 0;
        CICCos* pCos = static_cast<CICCos*>(pObject);
        const STypeID cosType(pCos->m_pCharRecord->wTypeBits);
        if ( !pCos->IsOwnerPartyMember() )
        {
            if ( pCos->CanAttack(bAlt) )
            {
                if ( !LocalPlayerHasPvpCape() && g_pLocalPlayer->m_byLevel < kLevelPvpFree )
                {
                    ShowSystemMessage(SYSMSG_TYPE_ATTACK, TEXT_PVP_LEVEL, SYSMSG_ATTACK_COLOR, 0, 1);
                    return 0;
                }
                if ( IsActionLocked() )
                    return 0;
                SetActionFlag(1);
                AttackTarget(dwId);
                return 1;
            }
            if ( cosType.IsTypeId_1_2_3_6() )
                ShowSystemMessageByType(0, g_TextStringManager.GetText(L"UIIT_MSG_QUEST_ERR_CAPTUREMONSTER_ATTACK")->c_str());
            return 0;
        }
        if ( cosType.IsTypeId_1_2_3_6() )
            ShowSystemMessageByType(0, g_TextStringManager.GetText(L"UIIT_MSG_QUEST_ERR_CAPTUREMONSTER_ATTACK")->c_str());
        else if ( !cosType.IsTypeId_1_2_3_8() && !cosType.IsTypeId_1_2_3_7() && bAlt )
            ShowSystemMessage(SYSMSG_TYPE_ATTACK, TEXT_COS_NOT_ATTACKABLE, SYSMSG_ATTACK_COLOR, 0, 1);
        return 0;
    }

    // A monster, a fortress structure or a guard: Ctrl+click, or a click on the selected one while the
    // click option (window 16, inline 0x778120) is set, selects it and attacks.
    const bool bMonster = pObject->IsKindOf(&g_CICMonsterRuntimeClass);
    const bool bStruct  = !bMonster && pObject->IsKindOf(&g_CICATStructRuntimeClass);
    const bool bGuard   = !bMonster && !bStruct && pObject->IsKindOf(&g_CICGuardRuntimeClass);
    if ( !bMonster && !bStruct && !bGuard )
        return 0;
    if ( !bCtrl )
    {
        if ( dwId != m_dwSelectedObjectId )
            return 0;
        // inline 0x778120: the target window shows a target (its ref object id).
        CIFTargetWindow* pTargetWnd =
            static_cast<CIFTargetWindow*>(m_windows.FindValueByKey(WND_EVENT_VALUE_16, true));
        if ( !pTargetWnd->m_dwRefObjId )
            return 0;
    }

    SetSelectedTarget(pObject);
    if ( bCtrl )
    {
        m_bSelectRequested = 0;
        SendSelectTargetPacket(dwId);
        bSelected = 1;
    }

    if ( bStruct )
    {
        // Only in a fortress war: a siege guild attacks the gates (TypeID 1/2/5/5) only; another guild
        // attacks the other structures, and a gate only as an enemy (relation 0xCC).
        if ( !g_GlobalDataManager.IsFortressWarActive(g_pLocalPlayer->QuerySiegeFortress()) )
            return bSelected;
        const int nRelation = g_charDependentData.GetGuildRelationshipCode(
            static_cast<CICATStruct*>(pObject)->GetGuildId());
        const STypeID structType = g_GlobalDataManager.GetTIDFromObjectID(pObject->m_dwRefObjId);
        if ( g_charDependentData.IsSiegeGuild(g_pLocalPlayer->GetGuildId()) )
        {
            if ( !structType.IsTypeId_1_2_5_5() )
                return bSelected;
        }
        else if ( structType.IsTypeId_1_2_5_5() && nRelation != kRelationOther )
        {
            return bSelected;
        }
        SendSelectTargetPacket(dwId);
    }
    else if ( bGuard )
    {
        if ( !g_GlobalDataManager.IsFortressWarActive(g_pLocalPlayer->QuerySiegeFortress()) )
            return bSelected;
        const int nRelation = g_charDependentData.GetGuildRelationshipCode(
            static_cast<CICGuard*>(pObject)->GetGuildId());
        if ( nRelation != kRelationOnlyTarget && nRelation != kRelationOther )
            return bSelected;
        SendSelectTargetPacket(dwId);
    }

    if ( IsActionLocked() )
        return bSelected;
    SetActionFlag(1);
    AttackTarget(dwId);
    return 1;
}

// 0x79DBD0
void CGInterface::ToggleNpcTradeWnd(int nNpcKind, BYTE bOpen)
{
    if ( bOpen )
    {
        if ( m_by7B4 )
            return;
        SetBaseValue(CURSOR_NPC_TRADE);
        HideMainPopupWnd();
        m_by7B4 = 1;

        CIFWnd* pTradeWnd;
        if ( nNpcKind == kNpcKindStorage )
        {
            // the storage (19) beside the inventory
            static_cast<CIFWnd*>(m_pMainPopupWnd)->SetVisible(1);
            GetMainPopup()->SetPanel(PANEL_INVENTORY);
            static_cast<CIFWnd*>(m_pMainPopupWnd)->RequestTailReorder();
            pTradeWnd = m_windows.FindValueByKey(WND_STORAGE, true);
            pTradeWnd->SetVisible(1);
            POINT pt;
            pTradeWnd->GetPosition(&pt);
            pTradeWnd->MoveToAlias(pt.x, pt.y);
            pTradeWnd->RequestTailReorder();
            m_by7B6 = 1;
        }
        else
        {
            if ( m_set4FC.find(kTalkOptionPetTrade) != m_set4FC.end() )
            {
                // the trade COS trades with the NPC
                CIFWnd* pCosManager = m_windows.FindValueByKey(CONTROL_COS_MANAGER, true);
                if ( static_cast<CIFCOSManager*>(pCosManager)->SelectCOSByType(kCosTypeTradeCos) )
                    static_cast<CIFCOSManager*>(m_windows.FindValueByKey(CONTROL_COS_MANAGER, true))->RelayToActiveCOSControl(0, 0xFF);
            }
            else if ( m_set4FC.find(kTalkOptionShop) != m_set4FC.end() )
            {
                static_cast<CIFWnd*>(m_pMainPopupWnd)->SetVisible(1);
                GetMainPopup()->SetPanel(PANEL_INVENTORY);
                static_cast<CIFWnd*>(m_pMainPopupWnd)->RequestTailReorder();
            }
            pTradeWnd = m_windows.FindValueByKey(WND_NPC_STORE, true);
            pTradeWnd->SetVisible(1);
            static_cast<CIFStoreForPackage*>(pTradeWnd)->SetTitleText(*static_cast<CIF_NPCWindow*>(m_pWnd30)->GetNpcName());
            POINT pt;
            pTradeWnd->GetPosition(&pt);
            pTradeWnd->MoveToAlias(pt.x, pt.y);
            pTradeWnd->RequestTailReorder();
            m_by7B5 = 1;
        }
        OnWndToggled(pTradeWnd);
        return;
    }

    // Close: a trade COS still trading at the shop keeps it open behind the trade-shop warning.
    CIFStoreForPackage* pStore = static_cast<CIFStoreForPackage*>(m_windows.FindValueByKey(WND_NPC_STORE, true));
    CCOSDataMgr* pCosData = g_pLocalPlayer->GetCosDataMgr();
    SCOSInfo* pCos = pCosData->FindCos(pCosData->m_dwCurrentCosId);
    if ( !pCos || !pStore->HasTradeGoods() || !pStore->IsCosTradeMode() || !pCos->GetInventoryFlag()
         || static_cast<CIFMagicStateBoard*>(m_windows.FindValueByKey(WND_MAGIC_STATE_22, true))
                ->HasState(kMagicStateTradeMode, 0) )
    {
        pStore->UpdateSellAllButtonForCos();
        SendNpcCloseRequest();
        return;
    }
    if ( nNpcKind == kNpcKindStorage || m_set4FC.find(kTalkOptionPetTrade) == m_set4FC.end() )
        return;
    CIFMessageBox* pBox = CreateSimpleMsgBox(
        GetParent(), *g_TextStringManager.GetText(L"UIIT_MSG_SPECIALTY_TRADESHOP_WINDOW"),
        LWString(L"UIIT_STT_CONFIRM_BOX"), 1, this);
    if ( pBox )
        pBox->SetParam("simple_msgbox_type", kSimpleMsgBoxTradeShop);
}

// --- the hotkey commands (config\command.txt ids) ---

namespace
{
    // The hotkey command ids (config\command.txt).
    enum
    {
        HOTKEY_SIT                 = 1000,
        HOTKEY_WALK_RUN            = 1001,
        HOTKEY_ATTACK_SELECTED     = 1002,
        HOTKEY_TRACE_SELECTED      = 1003,
        HOTKEY_SELECT_NEAR_MONSTER = 1005,
        HOTKEY_EXCHANGE            = 1006,
        HOTKEY_PARTY_SETTING       = 1007,
        HOTKEY_PICK_UP_ITEM        = 1008,
        HOTKEY_STALL               = 1009,
        HOTKEY_ENCHANT             = 1010,
        HOTKEY_NAME_EFFECT         = 1011,
        HOTKEY_AUTO_POTION         = 1012,
        HOTKEY_PANEL_77            = 1014,
        HOTKEY_FORTRESS_RETURN     = 1015,
        HOTKEY_PARTY_MATCH         = 1016,
        HOTKEY_FREE_PVP            = 1017,
        HOTKEY_EMOTION_FIRST       = 4000,   // 4000 .. 4006 and 4011: the emotions (request 0x3091)
        HOTKEY_EMOTION_LAST        = 4011,
        HOTKEY_PET_COMMAND         = 5000
    };
    const WORD kOpEmotion              = 0x3091;
    const BYTE kActionExecute          = 1;
    const BYTE kActionPickUp           = 2;
    const BYTE kActionTrace            = 3;
    const BYTE kActionTargetEntity     = 1;
    const BYTE kCosCommandHotkey       = 11;
    const WORD kCosStateNoCommand      = 0x2000;   // CICharactor::m_wActiveStates: the COS takes no command
    const BYTE kNameEffectHidden       = 0x02;     // CICUser::GetNameEffects
    const BYTE kObjectKindStallable    = 4;        // GetObjectKind of a player that may open a stall
    const WORD kObjectStateNoPickUp    = 0x0400;   // CICharactor::m_wActiveStates
    const WORD kObjectStateShowPickUp  = 0x0001;
    const int  PICK_UP_LOOKUP_LINE_1   = 3649;     // GInterfaceSend.cpp lines of GetGidObjectChecked
    const int  PICK_UP_LOOKUP_LINE_2   = 3658;
    const char* const s_szInterfaceSendFile = "D:\\vss-od\\Silkroad\\Client\\client\\GInterfaceSend.cpp";
    const int  kSimpleMsgBoxAvatarShop = 3;

    // The emotion byte of the commands 4000 .. 4011 (-1: none).
    int EmotionOfHotkey(DWORD dwCommandId)
    {
        switch ( dwCommandId )
        {
        case 4000: return 0;
        case 4001: return 6;
        case 4002: return 1;
        case 4003: return 5;
        case 4004: return 2;
        case 4005: return 3;
        case 4006: return 4;
        case 4011: return 0;
        default:   return -1;
        }
    }
}

// 0x793B00
void CGInterface::OnHotkeyCommand(int /*nUnused*/, DWORD dwCommandId)
{
    if ( IsUiBlockingInput(0) )
        return;
    g_GlobalDataManager.RequestHotkeyGuide(dwCommandId);

    if ( dwCommandId >= HOTKEY_EMOTION_FIRST )
    {
        if ( dwCommandId == HOTKEY_PET_COMMAND )
        {
            // the summoned pet takes the hotkey command
            if ( !g_pLocalPlayer )
                return;
            CCOSDataMgr* pCosData = g_pLocalPlayer->GetCosDataMgr();
            SCOSInfo* pCos = pCosData->FindCos(pCosData->m_dwCurrentCosId);
            if ( !pCos || !pCos->IsStateTwoOrThree() )
                return;
            CIGIDObject* pCosObject = CIGIDObject::GetGidObject(pCos->dwCosId);
            if ( !pCosObject || (static_cast<CICharactor*>(pCosObject)->m_wActiveStates & kCosStateNoCommand)
                 || !BeginNetRequest(kOpCosAction, FALSE) )
                return;
            CMsgStreamBuffer msg(kOpCosAction);
            msg.BeginWrite();
            msg << pCos->dwCosId << kCosCommandHotkey;
            msg.BeginRead();
            SendNetMessage(&msg);
            return;
        }
        const int nEmotion = (dwCommandId <= HOTKEY_EMOTION_LAST) ? EmotionOfHotkey(dwCommandId) : -1;
        if ( nEmotion < 0 || !BeginNetRequest(kOpEmotion, FALSE) )
            return;
        CMsgStreamBuffer msg(kOpEmotion);
        msg.BeginWrite();
        msg << (BYTE)nEmotion;
        msg.BeginRead();
        SendNetMessage(&msg);
        return;
    }

    switch ( dwCommandId )
    {
    case HOTKEY_SIT:
        g_pLocalPlayer->RequestSitToggle();
        break;
    case HOTKEY_WALK_RUN:
        g_pLocalPlayer->RequestMotionToggle();
        break;
    case HOTKEY_ATTACK_SELECTED:
        if ( CIGIDObject* pTarget = CIGIDObject::GetGidObject(m_dwSelectedObjectId) )
            HandleObjectInteraction(pTarget);
        break;
    case HOTKEY_TRACE_SELECTED:
        if ( !IsActionLocked() )
        {
            SetActionFlag(1);
            if ( BeginNetRequest(kOpPlayerAction, FALSE) )
            {
                CMsgStreamBuffer msg(kOpPlayerAction);
                msg.BeginWrite();
                msg << kActionExecute << kActionTrace << kActionTargetEntity << m_dwSelectedObjectId;
                msg.BeginRead();
                SendNetMessage(&msg);
            }
        }
        break;
    case HOTKEY_SELECT_NEAR_MONSTER:
    {
        const DWORD dwMonsterId = CICMonster::FindNearestMonsterGID();
        if ( dwMonsterId && !m_bSelectRequested )
            SendSelectTargetPacket(dwMonsterId);
        break;
    }
    case HOTKEY_EXCHANGE:
        g_InterfaceNetSender.SendExchangeRequest(0);
        break;
    case HOTKEY_PARTY_SETTING:
        GetMainPopup()->GetPartyWnd()->OnInviteButton();
        break;
    case HOTKEY_PICK_UP_ITEM:
    {
        const DWORD dwItemId = FindNearestItemId();
        if ( !dwItemId )
            break;
        CIItem* pFirst = static_cast<CIItem*>(
            CIGIDObject::GetGidObjectChecked(dwItemId, s_szInterfaceSendFile, PICK_UP_LOOKUP_LINE_1));
        if ( (pFirst && pFirst->m_dwOwnerId == (DWORD)-1)
             || (g_pLocalPlayer->m_wActiveStates & kObjectStateNoPickUp) || IsUiBlockingInput(0) )
            break;
        CIItem* pItem = static_cast<CIItem*>(
            CIGIDObject::GetGidObjectChecked(dwItemId, s_szInterfaceSendFile, PICK_UP_LOOKUP_LINE_2));
        // A free item, one of a party member while in a party, or the own one.
        if ( !pItem->m_bHasOwner
             || (g_charDependentData.IsPartyActive() && g_charDependentData.HasPartyMember(pItem->m_dwOwnerId))
             || pItem->m_dwOwnerId == g_pLocalPlayer->GetAccountId() )
        {
            if ( !IsActionLocked() )
            {
                SetActionFlag(1);
                if ( BeginNetRequest(kOpPlayerAction, FALSE) )
                {
                    CMsgStreamBuffer msg(kOpPlayerAction);
                    msg.BeginWrite();
                    msg << kActionExecute << kActionPickUp << kActionTargetEntity << pItem->m_dwGID;
                    msg.BeginRead();
                    SendNetMessage(&msg);
                }
            }
        }
        else if ( g_pLocalPlayer->m_wActiveStates & kObjectStateShowPickUp )
        {
            ShowSystemMessage(1, 6162, kSystemMessageColor, 0, 1);
        }
        break;
    }
    case HOTKEY_STALL:
    {
        // A premium avatar shop state (consumable TypeID 3/3/3/4) on the magic state board asks first.
        CIFMagicStateBoard::ItemStateMap* pStates = static_cast<CIFMagicStateBoard*>(
            g_pCGInterface->m_windows.FindValueByKey(WND_MAGIC_STATE_22, true))->GetItemStateMap();
        bool bAvatarShop = false;
        for ( CIFMagicStateBoard::ItemStateMap::iterator it = pStates->begin(); it != pStates->end(); ++it )
        {
            const SItemRecord* pRecord = g_GlobalDataManager.GetItemData(it->second->dwRefItemId);
            if ( STypeID(pRecord->wTypeBits).IsTypeId_3_3_3(4) )
            {
                bAvatarShop = true;
                break;
            }
        }
        if ( bAvatarShop )
        {
            if ( !s_vecHiddenWindows.empty() )
                break;
            CIFMessageBox* pBox = g_pCGInterface->CreateSimpleMsgBox(
                g_pCGInterface, *g_TextStringManager.GetText(L"UIIT_MSG_PREMIUM_AVATAR_SHOP_USE"),
                LWString(L"UIIT_STT_CONFIRM_BOX"), 1, NULL);
            if ( pBox )
            {
                pBox->SetParam("simple_msgbox_type", kSimpleMsgBoxAvatarShop);
                pBox->SetVisible(1);
            }
            break;
        }
        if ( g_pLocalPlayer->GetObjectKind() != kObjectKindStallable )
        {
            ShowSystemMessage(10, 15419, kSystemMessageColor, 0, 1);
            break;
        }
        if ( !g_pCGInterface->ToggleStallWnd(1) )
            break;
        CIFStall* pStall = static_cast<CIFStall*>(m_windows.FindValueByKey(WND_STALL, true));
        CNIFWnd* pEnchant = g_NInterfaceResource.GetInterface(NIF_ENCHANT);   // inlined 0x799580
        if ( pEnchant && pEnchant->IsVisible() )
            ShowSystemMessage(18, 21526, kSystemMessageColor, 0, 1);
        else if ( g_pLocalPlayer->GetEquipCooldownSeconds() )
            ShowSystemMessage(1, 6196, kSystemMessageColor, 0, 1);
        else if ( !pStall->IsVisible() && !pStall->GetInputKind() )
        {
            pStall->ResetStall();
            pStall->SetOwner(g_dwLocalPlayerGID);
        }
        break;
    }
    case HOTKEY_ENCHANT:
        g_pCGInterface->ToggleEnchantWnd(g_NInterfaceResource.GetInterface(NIF_ENCHANT) ? 0 : 1);
        break;
    case HOTKEY_NAME_EFFECT:
    {
        const BYTE byEffects = g_pLocalPlayer->GetNameEffects();
        SendNameEffects((byEffects & kNameEffectHidden) ? (BYTE)(byEffects & ~kNameEffectHidden)
                                                        : (BYTE)(byEffects | kNameEffectHidden));
        break;
    }
    case HOTKEY_AUTO_POTION:
        ToggleAutoPotionWnd(1);
        break;
    case HOTKEY_PANEL_77:
        g_pCGInterface->ShowPanel77();
        break;
    case HOTKEY_FORTRESS_RETURN:
    {
        // Return to the fortress the own guild holds (unless the fourth panel's cooldown runs).
        LWString strGuildName = g_charDependentData.GetGuild()->strName;
        int nTextId = 31751;   // no fortress
        if ( !strGuildName.empty() )
        {
            const DWORD dwFortressId = g_GlobalDataManager.FindFortressIdByGuildName(strGuildName);
            if ( dwFortressId )
            {
                if ( g_pCGInterface->GetMainPopup()->GetActionWnd()->GetCooldown() <= 0 )
                {
                    g_InterfaceNetSender.SendOp705D(dwFortressId);
                    break;
                }
                nTextId = 31752;   // still cooling down
            }
        }
        ShowSystemMessage(31, nTextId, kSystemMessageColor, 0, 1);
        break;
    }
    case HOTKEY_PARTY_MATCH:
        g_pCGInterface->TogglePartyMatchWnd(m_windows.FindValueByKey(WND_PARTY_MATCH, true) ? 0 : 1);
        break;
    case HOTKEY_FREE_PVP:
        g_pLocalPlayer->ToggleFreePvpMode();
        break;
    default:
        break;
    }
}

// --- the left click, the item mall purchase and the message box answers ---

// CImitationObj (unported; base CIGIDObject): the placement preview of an item targeting.
extern SGWndRuntimeClass g_CImitationObjRuntimeClass;   // 0x00EEF64C


namespace
{
    const WORD  kOpItemOperationResult = 0xB034;   // the client-side item operation error {2, WORD text id}
    const WORD  kOpRebirth             = 0x3053;
    const WORD  kOpRequestAnswer       = 0x3080;   // {1, answer} / {2, WORD refusal text}
    const WORD  kOpRebirthAtNpc        = 0x7059;   // the set-rebirth-point answer {DWORD NPC}

    const int   kMallKindItemMall      = 12;       // SendBuyItemMallItem handles only this kind
    const BYTE  kItemOpBuyMallItem     = 24;       // SItemOperation::byOperation
    const int   kMallPointDevice       = 4;        // the payment device of the silk points
    const DWORD kPaymentKindSilk       = 3;        // GetPaymentDeviceKinds: a silk device
    const WORD  kTextMallNoSlots       = 0x1807;
    const WORD  kTextMallNoSilk        = 0x1880;
    const int   kMallDealingAssertLine = 3158;
    const char* const s_szSendFile     = "D:\\vss-od\\Silkroad\\Client\\client\\GInterfaceSend.cpp";

    const int   kTargetingModeItem     = 2;        // m_nTargetingMode: an item waits for its target
    const WORD  kStateBit0             = 0x0001;   // CICharactor::m_wActiveStates bit of state 0
    const BYTE  kStanceStall           = 4;        // CICharactor::m_byStance of a stall
    const float kTeleportWalkRange     = 800.0f;   // beyond it a clicked gate is walked to
    const float kTeleportApproach      = 640.0f;
    const float kStallOpenRange        = 100.0f;
    const float kStallApproach         = 80.0f;
    const float kNpcTalkRange          = 240.0f;
    const float kApproachStep          = 20.0f;    // m_f63C while approaching
    const int   TEXT_ITEM_NOT_OWNED    = 0x1812;
    const int   TEXT_ENCHANT_BUSY      = 21527;
    const int   SYSMSG_TYPE_ITEM       = 1;
    const int   SYSMSG_TYPE_STALL      = 18;

    const BYTE  kMaxLevelFreeRebirth   = 10;       // up to it the player may also revive in place
    const int   kCursorItemUse         = 166;      // the cursor of the silk-mall item use (SetCursor)
    const size_t kCrestImageSize       = 0x100;    // 16 x 16 palette indices
    const WORD  kTextGuildRefuse       = 0x4C16;

    // Post the client-side item operation error wTextId (0xB034) to the current process's handlers.
    void PostItemOperationError(WORD wTextId)
    {
        CMsgStreamBuffer msg(kOpItemOperationResult);
        msg.BeginWrite();
        BYTE byType = 2;
        msg << byType << wTextId;
        msg.BeginRead();
        g_pMainFrame->m_pProcess->DispatchToHandlers(&msg);
    }

    // Request wOpcode with the byte byFirst.
    void SendByte(WORD wOpcode, BYTE byFirst)
    {
        if ( !BeginNetRequest(wOpcode, FALSE) )
            return;
        CMsgStreamBuffer msg(wOpcode);
        msg.BeginWrite();
        msg << byFirst;
        msg.BeginRead();
        SendNetMessage(&msg);
    }
    // Request 0x3080 {1, byAnswer}: accept a request.
    void SendRequestAnswer(BYTE byAnswer)
    {
        if ( !BeginNetRequest(kOpRequestAnswer, FALSE) )
            return;
        CMsgStreamBuffer msg(kOpRequestAnswer);
        msg.BeginWrite();
        BYTE byAccept = 1;
        msg << byAccept << byAnswer;
        msg.BeginRead();
        SendNetMessage(&msg);
    }
    // Request 0x3080 {2, wTextId}: refuse a request.
    void SendRequestRefusal(WORD wTextId)
    {
        if ( !BeginNetRequest(kOpRequestAnswer, FALSE) )
            return;
        CMsgStreamBuffer msg(kOpRequestAnswer);
        msg.BeginWrite();
        BYTE byRefuse = 2;
        msg << byRefuse << wTextId;
        msg.BeginRead();
        SendNetMessage(&msg);
    }

    // The parameters "1" .. "dwCount" of the open message box of type nMsgType into adwParams (the rest
    // stay -1).
    // At most dwCapacity parameters are read (the original writes all dwCount of them into its fixed
    // stack array).
    void ReadMessageBoxParams(CGInterface* pInterface, int nMsgType, DWORD dwCount, DWORD* adwParams,
                              DWORD dwCapacity)
    {
        for ( DWORD i = 0; i < dwCapacity; ++i )
            adwParams[i] = (DWORD)-1;
        CIFMessageBox* pBox = pInterface->GetMessageBoxManager()->FindMessageBox(nMsgType);
        for ( DWORD i = 0; i < dwCount && i < dwCapacity; ++i )
        {
            char szName[128];
            sprintf_s(szName, sizeof(szName), "%d", i + 1);
            adwParams[i] = pBox->GetParam(szName);
        }
    }

    // The guild / union crest registration: read guildmark.bmp / unionmark.bmp of the program folder
    // into the crest image and use the crest item dwSlot with it; the reader's errors become messages.
    void RegisterCrest(CGInterface* pInterface, const char* pszBitmap, DWORD dwSlot)
    {
        LString strPath(g_pMainFrame->m_szProgramDir);
        strPath += pszBitmap;
        pInterface->m_pCrestImage = static_cast<BYTE*>(operator new(kCrestImageSize));
        switch ( BmpToPaletteIndices(strPath.c_str(), pInterface->m_pCrestImage, g_GlobalDataManager.m_abSilkData) )
        {
        case 0:
            g_pCGInterface->SendUseItemPacket(dwSlot, -1, -1);
            break;
        case 1:
            ShowTextMessage(pInterface, 0, L"UIIT_MSG_CREST_REGISTER_FAIL");
            break;
        case 2:
            ShowTextMessage(pInterface, 0, L"UIIT_MSG_CREST_REGISTER_ERROR");
            break;
        default:
            break;
        }
        free(pInterface->m_pCrestImage);   // operator new is malloc in this CRT
        pInterface->m_pCrestImage = NULL;
    }
}

// 0x777DD0
bool CGInterface::ExecuteActionAndClose(CIFMessageBox* pBox, int /*nUnused*/, LWString* /*pUnused*/)
{
    const int nMsgType = pBox->m_nMsgType;
    if ( nMsgType == CIFMessageBox::MSGBOX_PARTYMATCH_JOIN )
        OnMessageBoxResult(nMsgType, pBox->m_nAnswer, &pBox->m_wstrName, pBox->m_dwTargetId,
                           reinterpret_cast<DWORD>(pBox));
    else
        OnMessageBoxResult(nMsgType, pBox->m_nAnswer, &pBox->m_wstrName, pBox->m_dwTargetId,
                           pBox->GetParam("default"));
    return m_msgBoxManager.CloseMessageBoxByWnd(pBox);
}

// 0x793570
void CGInterface::HandleLeftClick(const MSG* pMsg)
{
    if ( IsUiBlockingInput(0) )
        return;
    GetKeyState(VK_CONTROL);
    const int bShift = GetKeyState(VK_SHIFT) & 0x8000;
    GetKeyState(VK_MENU);
    const BOOL bPlayerState0 = (g_pLocalPlayer->m_wActiveStates & kStateBit0) != 0;
    CIGIDObject* pObject = PickObjectAtScreenPosition(pMsg->pt.x, pMsg->pt.y, bShift | (bPlayerState0 ? 0 : 1));
    if ( pObject )
    {
        // an open or broken structure and an untargetable job monster cannot be clicked
        if ( pObject->IsKindOf(&g_CICATStructRuntimeClass)
             && (static_cast<CICATStruct*>(pObject)->IsOpen() || static_cast<CICATStruct*>(pObject)->IsBroken()) )
            pObject = NULL;
        if ( pObject && pObject->IsKindOf(&g_CICMonsterNPCRuntimeClass)
             && !static_cast<CICMonsterNPC*>(pObject)->IsTargetable() )
            pObject = NULL;
    }
    if ( pObject == g_pLocalPlayer && !(g_pLocalPlayer->m_wActiveStates & kStateBit0) )
        OnTargetChanged(g_pLocalPlayer->m_dwGID);

    if ( !pObject )
    {
        // a click on the ground
        if ( m_nTargetingMode == kTargetingModeItem )
        {
            ClearTargetHighlights();
            SetTargetingMode(0);
        }
        if ( m_windows.FindValueByKey(WND_NPC, true)->IsVisible() )
            SendNpcCloseRequest();
        SDungeonEntry& entry = g_pLocalPlayer->m_aDungeon[0];
        entry.byUnknown0 = 0;
        entry.dwUnknown1 = 0;
        entry.byUnknown5 = 0;
        MovePlayerFromMouse(pMsg, 0, 0);

        // resume the world map's suspended auto move
        CNIFWorldMap* pWorldMap = static_cast<CNIFWorldMap*>(GetWorldMapWnd());
        if ( !pWorldMap->IsDestinationMode() && pWorldMap->IsAutoMoveSuspended() && !pWorldMap->IsAutoMovePending() )
        {
            pWorldMap->SetAutoMoveSuspended(0);
            pWorldMap->SetAutoMovePending(1);
        }
        return;
    }

    HandleObjectInteraction(pObject);
    if ( m_nTargetingMode == kTargetingModeItem )
    {
        if ( pObject->IsKindOf(&g_CImitationObjRuntimeClass) )
        {
            if ( m_nTargetingMode == kTargetingModeItem )
            {
                RemoveTargetHighlights(pObject->m_dwEntityId);
                m_pTargetingObject->BeginItemTargeting(m_nTargetingContext);
            }
            return;
        }
        ClearTargetHighlights();
        SetTargetingMode(0);
    }

    const DWORD dwId = pObject->m_dwGID;
    if ( pObject->IsKindOf(&g_CITeleportGateRuntimeClass) )
    {
        if ( pObject->m_fDistanceToPlayer <= kTeleportWalkRange )
        {
            SendSelectTargetPacket(dwId);
            return;
        }
        m_f63C = kApproachStep;
        m_f638 = kTeleportApproach;
        m_dw634 = dwId;
        MovePlayerFromMouse(pMsg, 1, 0);
        return;
    }

    if ( pObject->IsKindOf(&g_CIItemRuntimeClass) )
    {
        CIItem* pItem = static_cast<CIItem*>(pObject);
        if ( pItem->m_dwOwnerId == (DWORD)-1 )
            return;
        if ( pItem->m_bHasOwner && !g_charDependentData.IsPartyActive() )
        {
            // another player's drop
            if ( pItem->m_dwOwnerId != g_pLocalPlayer->GetAccountId() )
                ShowSystemMessage(SYSMSG_TYPE_ITEM, TEXT_ITEM_NOT_OWNED, kSystemMessageColor, 0, 1);
            return;
        }
        if ( IsActionLocked() )
            return;
        SetActionFlag(1);
        if ( BeginNetRequest(kOpPlayerAction, FALSE) )
        {
            CMsgStreamBuffer msg(kOpPlayerAction);
            msg.BeginWrite();
            BYTE byCommand = 1;
            BYTE byAction = kActionPickUp;
            BYTE byTargetType = 1;
            msg << byCommand << byAction << byTargetType << dwId;
            msg.BeginRead();
            SendNetMessage(&msg);
        }
        return;
    }

    if ( !pObject->IsKindOf(&g_CICharactorRuntimeClass) )
        return;
    CICharactor* pCharactor = static_cast<CICharactor*>(pObject);
    SetSelectedTarget(pCharactor);
    if ( pObject->IsKindOf(&g_CICUserRuntimeClass) )
    {
        if ( bShift )   // inline 0x777D10: whisper to the clicked player
            static_cast<CIFChatViewer*>(g_pCGInterface->m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true))
                ->SetWhisperPrefix(&pObject->m_strName);
        if ( pCharactor->m_byStance == kStanceStall )
        {
            SendSelectTargetPacket(dwId);
            CNIFWnd* pEnchant = g_NInterfaceResource.GetInterface(NIF_ENCHANT);
            if ( pEnchant && pEnchant->IsVisible() )
                ShowSystemMessage(SYSMSG_TYPE_STALL, TEXT_ENCHANT_BUSY, kSystemMessageColor, 0, 1);
            else if ( pObject->m_fDistanceToPlayer > kStallOpenRange )
            {
                m_f63C = kApproachStep;
                m_dw634 = dwId;
                m_f638 = kStallApproach;
                MovePlayerFromMouse(pMsg, 1, 2);
            }
            else
            {
                g_InterfaceNetSender.SendOp70B3(dwId);
            }
            return;
        }
    }

    if ( pObject->IsKindOf(&g_CICMonsterRuntimeClass) || pObject->IsKindOf(&g_CICCosRuntimeClass) )
        m_bSelectRequested = 0;   // inline 0x7787B0
    if ( m_bSelectRequested )
        return;
    if ( !pObject->IsKindOf(&g_CICNPCRuntimeClass) || pObject->m_fDistanceToPlayer <= kNpcTalkRange )
    {
        SendSelectTargetPacket(dwId);
        return;
    }
    m_f63C = kApproachStep;
    m_f638 = kNpcTalkRange;
    m_dw634 = dwId;
    MovePlayerFromMouse(pMsg, 1, 0);
}

// 0x7978A0
char CGInterface::SendBuyItemMallItem(int nMallKind, DWORD dwShopId, BYTE byTab, BYTE bySlot, __int64 llPrice,
                                      int nQuantity, int /*nUnused*/, __int64 llPointPrice, LString strItemCode)
{
    SItemOperation op;
    if ( nMallKind != kMallKindItemMall )
        return 0;

    if ( GetMainPopup()->GetInventory()->CountEmptySlots() < nQuantity )
    {
        PostItemOperationError(kTextMallNoSlots);
        return 0;
    }
    // the silk (own + gift, inline 0x778E10) and the silk points (inline 0x778E40)
    const int nSilk = (int)(m_dw4AC + m_dw4B0);
    const int nPoints = (int)m_dw4B4;
    if ( nSilk < (__int64)nQuantity * llPrice && nPoints < llPointPrice )
    {
        PostItemOperationError(kTextMallNoSilk);
        return 0;
    }
    CIFNewItemMall* pMall = static_cast<CIFNewItemMall*>(m_windows.FindValueByKey(WND_NEW_ITEM_MALL, true));
    const int nItemMallDealing = (int)pMall->m_dwPendingPurchase;   // the purchases in progress
    if ( nItemMallDealing <= 0 )
    {
        if ( !BSAssertDialog(kMallDealingAssertLine, s_szSendFile, "ItemMallDealing[%d] <= 0", nItemMallDealing) )
            __debugbreak();
        return 0;
    }

    const BYTE byShopIndex = g_GlobalDataManager.FindShopIndexInGroup(dwShopId);
    CRefShopGroupData* pShopGroup = g_GlobalDataManager.FindItemMallShopGroup();
    CMallItemData* pMallItem = pMall->m_pShopSlot->FindMallItem(dwShopId, byTab, bySlot);
    CSOPackageItem* pPackageItem = pMallItem->GetPackageItem();

    op.byOperation = kItemOpBuyMallItem;
    op.by014 = byShopIndex;
    op.strName = strItemCode;
    op.w012 = pShopGroup->GetData()->wGroupID;
    op.by002 = byTab;
    op.bySlotFrom = bySlot;
    op.wQuantity = (WORD)nQuantity;
    if ( GetPaymentDeviceKinds()[kMallPointDevice] != kPaymentKindSilk || !op.payment.GetKind3Price() )
    {
        op.payment.dwDeviceMask |= 1 << kMallPointDevice;
        op.payment.allPrice[kMallPointDevice] = llPointPrice;
    }
    op.dwObjectId = pPackageItem->GetPackage()->GetData()->nID;
    SetItemMovePending(1);
    if ( BeginNetRequest(kOpItemOperation, FALSE) )
    {
        CMsgStreamBuffer msg(kOpItemOperation);
        msg.BeginWrite();
        op.Serialize(&msg, 0);
        msg.BeginRead();
        SendNetMessage(&msg);
    }
    BSDebugOutput("SendNetMsgItemMall : ShopID(%d), Tab(%d), Index(%d)", dwShopId, byTab, bySlot);
    return 1;
}

// 0x797D90
void CGInterface::OnMessageBoxResult(int nMsgType, int nAnswer, LWString* pName, DWORD /*dwTargetId*/,
                                     DWORD dwParam)
{
    switch ( nMsgType )
    {
    case CIFMessageBox::MSGBOX_REBIRTH:
        if ( nAnswer == 1 )
            g_GlobalDataManager.EnableEventGuides();
        // 1: at the rebirth point; 2: in place (only up to level 10)
        if ( nAnswer == 1 )
            SendByte(kOpRebirth, 1);
        else if ( g_pLocalPlayer->GetMaxLevel() <= kMaxLevelFreeRebirth )
            SendByte(kOpRebirth, 2);
        break;
    case CIFMessageBox::MSGBOX_SKILL_RESURRECTION:
        SendRequestAnswer((BYTE)nAnswer);
        break;
    case CIFMessageBox::MSGBOX_SET_REBIRTH_POINT:
        if ( nAnswer == 1 )
        {
            const DWORD dwNpcId = static_cast<CIF_NPCWindow*>(GetChildById(WND_NPC))->GetNpcUniqueId();
            if ( BeginNetRequest(kOpRebirthAtNpc, FALSE) )
            {
                CMsgStreamBuffer msg(kOpRebirthAtNpc);
                msg.BeginWrite();
                msg << dwNpcId;
                msg.BeginRead();
                SendNetMessage(&msg);
            }
        }
        break;
    case CIFMessageBox::MSGBOX_PARTY_PROPOSAL:
        if ( nAnswer == 1 )
            g_InterfaceNetSender.SendPartyInviteAccept();
        else
            g_InterfaceNetSender.SendPartyInviteRefuse();
        break;
    case CIFMessageBox::MSGBOX_DEAL_ASK:
        g_InterfaceNetSender.SendExchangeAnswer((BYTE)nAnswer);
        break;
    case CIFMessageBox::MSGBOX_PARTY_PROPOSAL2:
        if ( nAnswer == 1 )
            g_InterfaceNetSender.SendPartyInvite2Accept();
        else
            g_InterfaceNetSender.SendPartyInvite2Refuse();
        break;
    case CIFMessageBox::MSGBOX_COS_CLEAN:
        if ( nAnswer == 1 )
            g_InterfaceNetSender.SendCosClean(dwParam);
        break;
    case CIFMessageBox::MSGBOX_PARTYMATCH_JOIN:
    {
        const CIFMessageBox* pBox = reinterpret_cast<const CIFMessageBox*>(dwParam);
        g_InterfaceNetSender.SendPartyMatchJoinReply(pBox->m_dwRequestParam1, pBox->m_dwRequestParam2,
                                                     nAnswer == 1 ? 1 : 0);
        break;
    }
    case CIFMessageBox::MSGBOX_GUILD_JOIN_REQUEST:
        if ( nAnswer == 1 )
            SendRequestAnswer(1);
        else
            SendRequestRefusal(kTextGuildRefuse);
        break;
    case CIFMessageBox::MSGBOX_GUILD_NAME_CONFIRM:
        if ( nAnswer == 1 )
            GetMessageBoxManager()->CreateMessageBox(g_pCGInterface, CIFMessageBox::MSGBOX_GUILD_CREATE, 0,
                                                     g_dwLocalPlayerGID, *pName);
        break;
    case CIFMessageBox::MSGBOX_GUILD_CREATE:
        if ( nAnswer == 1 )
            g_InterfaceNetSender.SendGuildCreate(pName);
        break;
    case CIFMessageBox::MSGBOX_GUILD_BREAK:
        if ( nAnswer == 1 )
            g_InterfaceNetSender.SendGuildDisband();
        break;
    case CIFMessageBox::MSGBOX_GUILD_SECESSION:
        if ( nAnswer == 1 )
            g_InterfaceNetSender.SendGuildLeave();
        break;
    case CIFMessageBox::MSGBOX_GUILD_CREST_REGISTER:
        if ( nAnswer != 1 )
            break;
        if ( g_charDependentData.GetGuild()->dw08 )
            ShowTextMessage(this, 0, L"UIIT_MSG_CREST_REGISTER_OVERLAP");
        else
            RegisterCrest(this, "guildmark.bmp", dwParam);
        break;
    case CIFMessageBox::MSGBOX_GUILD_CREST_DELETE:
        if ( nAnswer != 1 )
            break;
        if ( g_charDependentData.GetGuild()->dw08 )
            g_pCGInterface->SendUseItemPacket(dwParam, -1, -1);
        else
            ShowTextMessage(this, 0, L"UIIT_MSG_GUILD_DELETE_ERROR");
        break;
    case CIFMessageBox::MSGBOX_GUILD_NAME_GRANT:
        if ( nAnswer == 1 )
            g_InterfaceNetSender.SendGuildNicknameGrant(dwParam, pName);
        break;
    case CIFMessageBox::MSGBOX_UNION_CREST_REGISTER:
        if ( nAnswer != 1 )
            break;
        if ( g_charDependentData.m_dwAllianceId )
            ShowTextMessage(this, 0, L"UIIT_MSG_CREST_REGISTER_OVERLAP");
        else
            RegisterCrest(this, "unionmark.bmp", dwParam);
        break;
    case CIFMessageBox::MSGBOX_UNION_CREST_DELETE:
        if ( nAnswer != 1 )
            break;
        if ( g_charDependentData.m_dwAllianceId )
            g_pCGInterface->SendUseItemPacket(dwParam, -1, -1);
        else
            ShowTextMessage(this, 0, L"UIIT_MSG_UNION_DELETE_ERROR");
        break;
    case CIFMessageBox::MSGBOX_GUILD_RECALL:
    case CIFMessageBox::MSGBOX_NASRUN_START:
    case CIFMessageBox::MSGBOX_MAGIC_HOLE_GATE:
        if ( nAnswer == 1 )
            g_pCGInterface->SendUseItemPacket(dwParam, -1, -1);
        break;
    case CIFMessageBox::MSGBOX_GUILD_ALLY_JOIN:
        if ( nAnswer == 1 )
            SendRequestAnswer(1);
        else
            SendRequestRefusal(0);
        break;
    case CIFMessageBox::MSGBOX_SILKMALL_ENTER:
        if ( nAnswer == 1 )
        {
            // a shop with a limited stock asks the server for it first
            CRefShopGroupData* pShopGroup = g_GlobalDataManager.FindItemMallShopGroup();
            const WORD wGroupId = pShopGroup->GetData()->wGroupID;
            if ( g_GlobalDataManager.m_setStockQuantityKey.find(wGroupId)
                 != g_GlobalDataManager.m_setStockQuantityKey.end() )
                g_InterfaceNetSender.SendItemMallStockRequest(wGroupId);
            else
                ToggleNewItemMallWnd(1);
        }
        break;
    case CIFMessageBox::MSGBOX_SILKMALL_ITEM_USE:
        if ( nAnswer == 1 )
        {
            DWORD adwParams[3];
            ReadMessageBoxParams(this, CIFMessageBox::MSGBOX_SILKMALL_ITEM_USE, dwParam, adwParams, 3);
            g_pCGInterface->SendUseItemPacket(adwParams[0], adwParams[1], adwParams[2]);
        }
        if ( g_pCGInterface->m_nCursorOverride == kCursorItemUse )
            g_pCGInterface->SetCursor(-1);
        break;
    case CIFMessageBox::MSGBOX_SILKMALL_ITEM_CANCEL:
        if ( nAnswer == 1 )
            g_InterfaceNetSender.SendSilkMallItemCancel(dwParam, 0);
        break;
    case CIFMessageBox::MSGBOX_REVERSE_PORTAL:
        // CP949 "reverse return scroll used: to the previous portal location" / "... to the previous
        // death location" / "... to the designated coordinates"
        switch ( nAnswer )
        {
        case 1:
            BSDebugOutput("\xbf\xaa\xb1\xcd\xc8\xaf\xbc\xad \xbb\xe7\xbf\xeb : \xc0\xcc\xc0\xfc "
                          "\xc6\xf7\xc5\xbb\xc0\xe5\xbc\xd2\xb7\xce");
            g_pCGInterface->SendUseItemPacket(dwParam, 2, -1);
            break;
        case 2:
            BSDebugOutput("\xbf\xaa\xb1\xcd\xc8\xaf\xbc\xad \xbb\xe7\xbf\xeb : \xc0\xcc\xc0\xfc "
                          "\xc1\xd7\xc0\xba\xc0\xe5\xbc\xd2\xb7\xce");
            g_pCGInterface->SendUseItemPacket(dwParam, 3, -1);
            break;
        case 3:
            BSDebugOutput("\xbf\xaa\xb1\xcd\xc8\xaf\xbc\xad \xbb\xe7\xbf\xeb : \xc1\xf6\xc1\xa4\xb5\xc8 "
                          "\xc1\xc2\xc7\xa5\xb7\xce");
            g_pCGInterface->SendUseItemPacket(dwParam, 7, -1);
            break;
        default:
            break;
        }
        break;
    case CIFMessageBox::MSGBOX_FRIEND_REQUEST:
    {
        DWORD adwParams[2];
        ReadMessageBoxParams(this, CIFMessageBox::MSGBOX_FRIEND_REQUEST, dwParam, adwParams, 2);
        g_InterfaceNetSender.SendFriendRequestReply(adwParams[0], adwParams[1], nAnswer == 1 ? 1 : 0);
        break;
    }
    case CIFMessageBox::MSGBOX_REVERSE_PORTAL2:
    {
        DWORD adwParams[2];
        ReadMessageBoxParams(this, CIFMessageBox::MSGBOX_REVERSE_PORTAL2, dwParam, adwParams, 2);
        if ( nAnswer == 1 )
            g_InterfaceNetSender.SendReverseReturn(adwParams[0], adwParams[1], 2);
        else if ( nAnswer == 2 )
            g_InterfaceNetSender.SendReverseReturn(adwParams[0], adwParams[1], 3);
        else if ( nAnswer == 3 )
            g_InterfaceNetSender.SendReverseReturn(adwParams[0], adwParams[1], 7);
        break;
    }
    case CIFMessageBox::MSGBOX_FORT_GUARD_SET:
    case CIFMessageBox::MSGBOX_FORT_SUMMON_SET:
        if ( nAnswer == 1 )
        {
            g_pCGInterface->SendUseItemPacket(dwParam, -1, -1);
            break;
        }
        // cancelled: leave the placement targeting and hide the marker
        m_nTargetingContext = -1;   // inline 0x7792B0
        SetTargetingMode(0);
        m_pSelectionDecal->m_bShown = 0;
        m_pSelectionDecal->m_dwTrackedGID = 0;
        break;
    default:
        break;
    }
}

// 0x780FE0
void CGInterface::StartLogoutCountdown(BYTE byMode, int nSeconds)
{
    KillTimer(TIMER_LOGOUT_COUNTDOWN);
    AddTimer(TIMER_LOGOUT_COUNTDOWN, 1000);
    m_bCountdownActive = byMode;
    m_dwCountdownDeadline = nSeconds;
    wchar_t szText[256];
    swprintf_s(szText, 256, g_TextStringManager.GetText(L"UIIT_MSG_LOGOUT_REMAIN_TIME")->c_str(), nSeconds);
    const LWString strText(szText);
    ShowNotificationIfNonEmpty(&strText);
    ShowSystemMessageByType(0, szText);
}

// 0x778A10
void CGInterface::AppendWindowRefChat(BYTE byIndex, const wchar_t* pszText, DWORD dwColor)
{
    static_cast<CIFChatModule*>(m_apWindowRef[byIndex])->AppendChatText(pszText, dwColor);
}


// --- the input / camera / selection paths (unit C_CGInterface_1) ---



namespace
{
    const int   COMMUNITY_CONTROL_BLOCK    = 0x3B;  // the block window in the community tab window
    const int   WND_TARGET                 = 16;    // CIFTargetWindow
    const int   WND_PLAYER_MINI_INFO       = 11;
    const int   WND_DELAY_GAUGE            = 40;    // CIFDelayGaugeBoard
    const int   WND_EQUIP_34               = 34;
    const int   WND_REGION_VIEW            = 83;    // CIFRegionView
    const int   WND_EQUIP_STATE_IMG        = 157;   // CEquipStateImg
    const int   ITEM_REUSE_GROUP_COUNT     = 15;
    const int   MSGBOX_REVIVE              = 3;     // the message box of a dead local player
    const DWORD TIMER_FORTRESS_REVIVE      = 22;
    const DWORD TIMER_GUILD_WAR_END        = 13;
    const int   CURSOR_DEFAULT_GAME        = 149;
    const BYTE  kActionCancel              = 2;     // request 0x7074 {2}: stop the current action
    const DWORD STOP_REQUEST_INTERVAL      = 2000;
    const int   TRANSIENT_ITEM_MAX         = 5;
    const BYTE  kTransientNoList           = 0xFF;
    const float CAMERA_ZOOM_MIN            = 10.0f;
    const float CAMERA_ZOOM_MAX            = 150.0f;
    const float CAMERA_PITCH_LIMIT         = 1.0707964f;
    const float CAMERA_PITCH_FADE          = -0.89999998f;   // a lower camera fades the local player
    const double MOUSE_TURN_SPEED          = 0.004999999888241291;
    const float CAMERA_TURN_ANGLE          = 0.2617994f;    // 15 degrees (TurnCameraToTarget)
    const DWORD CAMERA_TURN_STEPS          = 6;
    const int   CAMERA_MODE_COUNT          = 3;
    const int   CAMERA_MODE_PREVIOUS       = -2;
    const int   CAMERA_MODE_NEXT           = -1;
    const int   KEY_CONSOLE                = '~';   // the debug console
    const int   HOTKEY_PARTY_SELF          = '1';   // SelectPartyMemberByHotkey: '1' the player, '2'.. the members
    const BYTE  ENTRY_MODE_TITLE           = 0;     // CPSOuterInterface::m_nEntryMode of the title after a relog

    // The command code of each hotkey binding slot (TranslateHotkeyToCommand).
    const int   s_anHotkeyCommands[KEY_BINDING_COUNT] =
    {
        67, 73, 83, 65, 80, 81, 85, 77, 9, 72, 90, 88, 78, 71, 45, 36, 33, 46, 35, 34, 82, 84, 87, 69,
        89, 32793, 32794, 32795, 32796, 86, 76, 32799, 32800,
    };

    // The block window, child 0x3B of the community tab window (0x58EEB0 inlined).
    CNIFBlockWnd* CommunityBlockWnd()
    {
        CNIFWnd* pCommunityTab = static_cast<CNIFWnd*>(g_pCGInterface->GetCommunityTabWnd());
        return static_cast<CNIFBlockWnd*>(pCommunityTab->FindChildById(COMMUNITY_CONTROL_BLOCK));
    }

    // The wheel zoom of OnMouseWheel / HandleTargetingMouseWheel (inlined in both): the target distance
    // moves by a twentieth of the wheel delta (at least 10; at most 150 while the wheel zooms) and
    // becomes the camera's distance.
    void ZoomInterfaceCamera(CGInterface* pInterface, short nDelta)
    {
        pInterface->m_fCameraZoom = (float)(pInterface->m_fCameraZoom - (double)nDelta / 20.0);
        if ( pInterface->m_fCameraZoom <= CAMERA_ZOOM_MIN )
            pInterface->m_fCameraZoom = CAMERA_ZOOM_MIN;
        if ( pInterface->m_bWheelEnabled && pInterface->m_fCameraZoom >= CAMERA_ZOOM_MAX )
            pInterface->m_fCameraZoom = CAMERA_ZOOM_MAX;
        pInterface->m_fCameraDistance = pInterface->m_fCameraZoom;
        g_pMainFrame->m_Camera.fDistance = pInterface->m_fCameraZoom;
        pInterface->RefreshCameraAndWorldMap(1, 0);
        pInterface->UpdateCameraCollision(0);
    }
}

// 0x777A20
void CGInterface::RefreshWnd161()
{
    if ( m_pWnd161 )
        static_cast<CIFSupporterChatWnd*>(m_pWnd161)->RefreshSupporterList();
}

// 0x777C10
void CGInterface::ShowColoredSystemMessage(const wchar_t* pszText, DWORD dwColor, int nArg)
{
    static_cast<CIFChatViewer*>(m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true))
        ->AppendWideText(pszText, dwColor, nArg);
}

// 0x777F00
void CGInterface::RefreshQuickSlotBar()
{
    GetUnderMenuBar()->ApplyPendingQuickSlots();   // through the thunk 0x60BBD0
}

// 0x778310
int CGInterface::TranslateHotkeyToCommand(int* pnKey, const DWORD* pdwKeyData)
{
    int nKey = *pnKey;
    switch ( nKey )
    {
    case VK_LEFT:  return VK_LEFT;
    case VK_UP:    return VK_UP;
    case VK_RIGHT: return VK_RIGHT;
    case VK_DOWN:  return VK_DOWN;
    }

    // The scan code (bits 16..23 of the key data).
    const BYTE byScanCode = (BYTE)(*pdwKeyData >> 16);
    if ( byScanCode )
    {
        // The letter and digit rows: with the typing camera flag set they are no hotkeys; otherwise the
        // scan code gives the key (independent of the keyboard layout).
        const bool bLetterRow = (byScanCode >= 0x10 && byScanCode <= 0x19) || (byScanCode >= 0x1E && byScanCode <= 0x26)
                                || (byScanCode >= 0x2C && byScanCode <= 0x32);
        const bool bDigitRow  = byScanCode >= 0x02 && byScanCode <= 0x0B;
        if ( m_bCameraFlag3CE == 1 && bLetterRow )
            return -1;
        if ( bLetterRow || bDigitRow )
        {
            nKey = DirectInputScanToVirtualKey(byScanCode);
            *pnKey = nKey;
        }
        SetFocus(g_pMainFrame->GetHWnd());
    }

    for ( int i = 0; i < KEY_BINDING_COUNT; ++i )
    {
        if ( m_adwPrimaryKeyBinding[i] == (DWORD)nKey )
            return s_anHotkeyCommands[i];
    }
    return -1;
}

// 0x778B20
void CGInterface::HideWnd34AndRefreshEquipState()
{
    m_windows.FindValueByKey(WND_EQUIP_34, true)->SetVisible(0);
    static_cast<CEquipStateImg*>(m_windows.FindValueByKey(WND_EQUIP_STATE_IMG, true))->UpdateEquipmentCondition();
}

// 0x778FF0
BOOL CGInterface::HandleTargetingMouseInput(const MSG* pMsg)
{
    // The last cursor position (0xEEBFFC / 0xEEC000).
    static int s_nLastMouseX;
    static int s_nLastMouseY;

    if ( !m_nTargetingMode )
        return FALSE;

    if ( pMsg->message == WM_MOUSEMOVE )
    {
        const int x = (short)LOWORD(pMsg->lParam);
        const int y = (short)HIWORD(pMsg->lParam);
        // The camera turns while the button of the mouse control mode is held (option 1: the left
        // button, 0: the right one).
        if ( (g_pControler->IsMouseButtonDown(1) && ReadInterfaceOptionByte() == 1)
             || (g_pControler->IsMouseButtonDown(2) && !ReadInterfaceOptionByte()) )
        {
            SGFXCamera& camera = g_pMainFrame->m_Camera;
            if ( m_nCameraMode != 2 )
            {
                camera.fPitch = (float)(camera.fPitch - (double)(s_nLastMouseY - y) * MOUSE_TURN_SPEED);
                if ( camera.fPitch > CAMERA_PITCH_LIMIT )
                    camera.fPitch = CAMERA_PITCH_LIMIT;
            }
            g_pLocalPlayer->SetFadeMode(camera.fPitch < CAMERA_PITCH_FADE);
            if ( camera.fPitch < -CAMERA_PITCH_LIMIT )
                camera.fPitch = -CAMERA_PITCH_LIMIT;
            camera.fYaw = (float)(camera.fYaw - (double)(s_nLastMouseX - x) * MOUSE_TURN_SPEED);
            RefreshCameraAndWorldMap(1, 0);
            UpdateCameraCollision(0);
        }
        s_nLastMouseX = x;
        s_nLastMouseY = y;
        m_pTargetingObject->UpdateItemTargeting(pMsg);
    }
    else if ( pMsg->message == WM_LBUTTONDOWN )
    {
        return m_pTargetingObject->DispatchItemTargetAction(pMsg);
    }
    return TRUE;
}

// 0x7791A0
BOOL CGInterface::HandleTargetingMouseWheel(int nKeys, int nDelta, int x, int y)
{
    if ( !m_nTargetingMode )
        return FALSE;
    ZoomInterfaceCamera(this, (short)nDelta);
    return TRUE;
}

namespace
{
    const DWORD NIF_TARGET_MENU            = 174;   // res_ui\targetmenu.2dt (the right-click menu)
    const int   DRAG_CANCEL_PIXELS         = 5;
    const int   CAMERA_MODE_QUARTER        = 2;     // the quarter view keeps its pitch
    const int   MOUSE_BUTTON_RIGHT         = 1;     // CControler::IsMouseButtonDown
    const int   MOUSE_BUTTON_MIDDLE        = 2;
    const BYTE  CAMERA_BUTTON_MIDDLE       = 1;     // ReadInterfaceOptionByte: the camera turns with
                                                    // the middle button (0: the right one)

    // The cursor of a drag returns to where the drag began (game option 0x1C); pMsg's point becomes
    // that place in client coordinates.
    void RestoreDragCursor(CGInterface* pInterface, MSG* pMsg)
    {
        POINT& ptDrag = pInterface->m_ptDragStart;
        if ( ptDrag.x || ptDrag.y )
            SetCursorPos(ptDrag.x, ptDrag.y);
        POINT pt = ptDrag;
        pInterface->m_bDragMoved = 0;
        ScreenToClient(g_pMainFrame->GetHWnd(), &pt);
        pMsg->pt.x = pt.x;
        pMsg->pt.y = pt.y;
    }

    // A camera button released without moving (game option 0x1A): the target menu opens at the
    // cursor over a selected player.
    void OpenTargetMenu(CGInterface* pInterface, const MSG* pMsg)
    {
        if ( pInterface->m_bDragging == 1 && pInterface->SelectPlayerUnderCursor(pMsg)
             && !g_NInterfaceResource.GetInterface(NIF_TARGET_MENU) )
        {
            g_NInterfaceResource.LoadInterfaceFile("res_ui\\targetmenu.2dt", g_pCGInterface, false)
                ->MoveTo(pMsg->pt.x, pMsg->pt.y);
        }
    }

    // A camera button pressed or released moved the mouse more than 5 pixels: no target menu.
    void CheckDragDistance(CGInterface* pInterface, const MSG* pMsg)
    {
        if ( abs(pInterface->m_nMouseX - pMsg->pt.x) > DRAG_CANCEL_PIXELS
             || abs(pInterface->m_nMouseY - pMsg->pt.y) > DRAG_CANCEL_PIXELS )
            pInterface->m_bDragging = 0;
    }
}

// 0x77C260 (slot 17)
char CGInterface::DispatchInputTree(MSG* pMsg)
{
    // The last cursor position of a camera turn (0xEEC00C / 0xEEC010).
    static int s_nLastMouseX;
    static int s_nLastMouseY;

    if ( m_bInputLock == 1 )
        return 1;
    if ( m_nTargetingMode && HandleTargetingMouseInput(pMsg) )
        return 1;

    const SGameOptions& options = g_Game.m_gameOptions;
    switch ( pMsg->message )
    {
    case WM_CLOSE:
        g_pMainFrame->SetNextProcess(&g_CPSQuitRuntimeClass);   // slot 10
        return 1;

    case WM_MOUSEMOVE:
    {
        const int x = (short)LOWORD(pMsg->lParam);
        const int y = (short)HIWORD(pMsg->lParam);
        // The camera turns while its button is held.
        if ( (g_pControler->IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && ReadInterfaceOptionByte() == CAMERA_BUTTON_MIDDLE)
             || (g_pControler->IsMouseButtonDown(MOUSE_BUTTON_MIDDLE) && !ReadInterfaceOptionByte()) )
        {
            SGFXCamera& camera = g_pMainFrame->m_Camera;
            if ( m_nCameraMode != CAMERA_MODE_QUARTER && options.byOption1B )
            {
                camera.fPitch = (float)(camera.fPitch - (double)(s_nLastMouseY - y) * MOUSE_TURN_SPEED);
                if ( camera.fPitch > CAMERA_PITCH_LIMIT )
                    camera.fPitch = CAMERA_PITCH_LIMIT;
            }
            g_pLocalPlayer->SetFadeMode(camera.fPitch < CAMERA_PITCH_FADE);
            if ( options.byOption1B )
            {
                if ( camera.fPitch < -CAMERA_PITCH_LIMIT )
                    camera.fPitch = -CAMERA_PITCH_LIMIT;
                camera.fYaw = (float)(camera.fYaw - (double)(s_nLastMouseX - x) * MOUSE_TURN_SPEED);
            }
            RefreshCameraAndWorldMap(1, 0);
            UpdateCameraCollision(0);
        }
        s_nLastMouseX = x;
        s_nLastMouseY = y;
        return 1;
    }

    case WM_LBUTTONDOWN:
        SetFocus(g_pMainFrame->GetHWnd());
        m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true)->GetParent()->SetFocusWindow();
        if ( options.byOption1A )
            g_NInterfaceResource.RemoveInterface(NIF_TARGET_MENU);
        GetUnderMenuBar()->SetMenuVisible(0);
        HandleLeftClick(pMsg);
        return 1;

    case WM_LBUTTONUP:
        CancelTargetMenuAction();
        return 1;

    case WM_LBUTTONDBLCLK:
        HandleDoubleClick(pMsg);
        return 1;

    case WM_RBUTTONDOWN:
        if ( options.byOption1A )
        {
            m_bDragging = 1;
            g_NInterfaceResource.RemoveInterface(NIF_TARGET_MENU);
        }
        if ( !ReadInterfaceOptionByte() )
        {
            GetCursorPos(&m_ptDragStart);
            if ( options.byOption1C )
                m_bDragMoved = 1;
        }
        GetUnderMenuBar()->SetMenuVisible(0);
        m_pCameraSlid->m_bTurning = 0;
        SetCapture();
        // a right click cancels a forced cursor (and a waiting socket operation)
        if ( g_pCGInterface->m_nCursorOverride >= 0 )
        {
            CNIFEnchantWnd* pEnchant = static_cast<CNIFEnchantWnd*>(g_NInterfaceResource.GetInterface(NIF_ENCHANT));
            if ( pEnchant && pEnchant->m_by7A0 == 1 )
            {
                CNIFSocketWnd* pSocket = static_cast<CNIFSocketWnd*>(pEnchant->m_pSocketWnd);
                if ( !pSocket->m_bBusy
                     && (pSocket->m_nState == CNIFSocketWnd::STATE_MAKE || pSocket->m_nState == CNIFSocketWnd::STATE_REMOVE) )
                    pSocket->CancelOperation();
            }
            SetCursor(-1);
        }
        if ( ReadInterfaceOptionByte() == CAMERA_BUTTON_MIDDLE )
        {
            GetUnderMenuBar()->ActivateShortcut(0);
            return 1;
        }
        m_nMouseX = pMsg->pt.x;
        m_nMouseY = pMsg->pt.y;
        return 1;

    case WM_RBUTTONUP:
        if ( options.byOption1B && !ReadInterfaceOptionByte() )
            CheckDragDistance(this, pMsg);
        if ( options.byOption1C && !ReadInterfaceOptionByte() )
            RestoreDragCursor(this, pMsg);
        if ( options.byOption1A )
            OpenTargetMenu(this, pMsg);
        m_ptDragStart.x = 0;
        m_ptDragStart.y = 0;
        ReleaseCapture();
        return 1;

    case WM_MBUTTONDOWN:
        if ( ReadInterfaceOptionByte() )
        {
            m_nMouseX = pMsg->pt.x;
            m_nMouseY = pMsg->pt.y;
        }
        else
        {
            GetUnderMenuBar()->ActivateShortcut(0);
        }
        if ( ReadInterfaceOptionByte() == CAMERA_BUTTON_MIDDLE )
            SetCapture();
        if ( ReadInterfaceOptionByte() == CAMERA_BUTTON_MIDDLE )
        {
            GetCursorPos(&m_ptDragStart);
            if ( options.byOption1C )
                m_bDragMoved = 1;
        }
        return 1;

    case WM_MBUTTONUP:
        if ( ReadInterfaceOptionByte() == CAMERA_BUTTON_MIDDLE )
            ReleaseCapture();
        if ( options.byOption1B && !ReadInterfaceOptionByte() )
            CheckDragDistance(this, pMsg);
        if ( options.byOption1C && ReadInterfaceOptionByte() == CAMERA_BUTTON_MIDDLE )
        {
            RestoreDragCursor(this, pMsg);
            OpenTargetMenu(this, pMsg);
            m_ptDragStart.x = 0;
            m_ptDragStart.y = 0;
        }
        return 1;

    default:
        return 0;
    }
}

// 0x77B000
void CGInterface::ResetInteractionWindows()
{
    m_bSelectRequested = 0;   // inline 0x7787B0
    static_cast<CIFMagicStateBoard*>(m_windows.FindValueByKey(WND_MAGIC_STATE_22, true))->ClearMagicStates(1);
    static_cast<CIFPlayerMiniInfo*>(m_windows.FindValueByKey(WND_PLAYER_MINI_INFO, true))->StopHwanAnimation();
    static_cast<CIFDelayGaugeBoard*>(m_windows.FindValueByKey(WND_DELAY_GAUGE, true))->ClearDelays();
    static_cast<CIFCOSManager*>(GetCosManagerWnd())->RelayFlagToActiveCOSControl(0);
    for ( int nGroup = 0; nGroup < ITEM_REUSE_GROUP_COUNT; ++nGroup )
        m_pItemReuseDelay->RemoveDelay(nGroup);
}

// 0x77B460 (slot 36)
int CGInterface::OnMouseWheel(int nKeys, int nDelta, int x, int y)
{
    if ( m_bInputLock == 1 )
        return 1;
    if ( m_nTargetingMode )
        return HandleTargetingMouseWheel(nKeys, nDelta, x, y);
    ZoomInterfaceCamera(this, (short)nDelta);
    return 1;
}

// 0x77B540
void CGInterface::CloseInteractionWindows()
{
    m_msgBoxManager.ClearMessageBoxes();
    if ( g_NInterfaceResource.GetInterface(NIF_ENCHANT) )   // inlined 0x799580
        ToggleEnchantWnd(0);
    if ( g_NInterfaceResource.GetInterface(NIF_STALL_NETWORK) )   // inlined 0x778A40
        ToggleStallNetworkWnd(0);
}

// 0x77B5E0
BOOL CGInterface::SelectPlayerUnderCursor(const MSG* pMsg)
{
    if ( !(g_pLocalPlayer->m_wActiveStates & 1) )
        return FALSE;
    CIGIDObject* pObject = PickObjectAtScreenPosition(pMsg->pt.x, pMsg->pt.y, GetKeyState(VK_SHIFT) & 0x8000);
    if ( !pObject || !pObject->IsKindOf(&g_CICUserRuntimeClass) )
        return FALSE;
    SetSelectedTarget(pObject);
    SendSelectTargetPacket(pObject->m_dwGID);
    return TRUE;
}

// 0x77B660
void CGInterface::UpdateActionControllers(BYTE byGroup, int nRemainTime, int nTotalTime)
{
    m_pItemReuseDelay->AddGroupDelay(byGroup, nRemainTime, nTotalTime);
    m_pSkillCoolTime->AddGroupCooldown(byGroup, nRemainTime, nTotalTime);
}

// 0x77B7D0
void CGInterface::TurnCameraToTarget(DWORD dwTargetId)
{
    if ( !CIGIDObject::GetGidObject(dwTargetId) )
        return;
    CIGIDObject* pTarget = CIGIDObject::GetGidObject(dwTargetId);
    const D3DXVECTOR3& vFrom = g_pLocalPlayer->m_vWorldPos;
    m_pCameraSlid->SetTurnTargetYawPitch(vFrom.x, vFrom.y, vFrom.z, pTarget->m_vWorldPos.x, pTarget->m_vWorldPos.y,
                                         pTarget->m_vWorldPos.z, CAMERA_TURN_ANGLE, CAMERA_TURN_STEPS);
    m_pCameraSlid->m_dwStepUnit = g_pMainFrame->m_FrameTimer.m_nFps;
    m_pCameraSlid->m_fDistance = m_fCameraDistance;
}

// 0x77E730
void CGInterface::HideMainPopupWindows()
{
    m_bSelectRequested = 0;   // inline 0x7787B0
    m_set4FC.clear();
    m_windows.FindValueByKey(WND_EXCHANGE, true)->SetVisible(0);
    m_windows.FindValueByKey(WND_NPC_STORE, true)->SetVisible(0);
    m_windows.FindValueByKey(WND_STORAGE, true)->SetVisible(0);
    m_windows.FindValueByKey(CONTROL_MAIN_POPUP, true)->SetVisible(0);
}

// 0x77F150 (index ClearPendingActionAndNotify)
void CGInterface::CancelLogoutCountdown()
{
    KillTimer(TIMER_LOGOUT_COUNTDOWN);
    m_dwCountdownDeadline = 0x7FFFFFFF;
    m_bCountdownActive = 0;
    const LWString strText(*g_TextStringManager.GetText(L"UIIT_MSG_LOGOUT_REMAIN_TIME_CANCLE"));
    ShowNotificationIfNonEmpty(&strText);
    ShowSystemMessageByType(0, strText.c_str());
}

// 0x77F230 (stdcall in the original; ECX unused)
BOOL CGInterface::SelectPartyMemberByHotkey(int nKey)
{
    CIFQuickPartyWnd* pQuickParty = GetQuickPartyWnd();
    if ( nKey == HOTKEY_PARTY_SELF )
    {
        g_pCGInterface->SendSelectTargetPacket(g_pLocalPlayer->m_dwGID);
        return TRUE;
    }
    CIFQuickPartySlot* pSlot = pQuickParty->GetSlotAt(nKey - (HOTKEY_PARTY_SELF + 1));
    if ( !pSlot )
        return FALSE;
    const LWString strName(*pSlot->GetName());
    const DWORD dwGID = CIGIDObject::GetGidByName(strName);
    g_pCGInterface->SendSelectTargetPacket(dwGID);
    return TRUE;
}

// 0x780420
void CGInterface::SetCameraMode(int nMode)
{
    m_nCameraMode = nMode;
    const wchar_t* pszKey;
    switch ( nMode )
    {
    case 0:  pszKey = L"UIIT_STT_CHANGED_SIGHT_FREE_DESC";         break;
    case 1:  pszKey = L"UIIT_STT_CHANGED_SIGHT_THIRD_PERSON_DESC"; break;
    case 2:  pszKey = L"UIIT_STT_CHANGED_SIGHT_QUARTER_VIEW_DESC"; break;
    default: return;
    }
    const LWString strText(*g_TextStringManager.GetText(pszKey));
    ShowSystemMessageByType(0, strText.c_str());
    ShowNotificationIfNonEmpty(&strText);
}

// 0x780590
void CGInterface::CycleCameraMode(int nMode)
{
    if ( nMode == CAMERA_MODE_NEXT )
    {
        if ( ++m_nCameraMode >= CAMERA_MODE_COUNT )
            m_nCameraMode = 0;
    }
    else if ( nMode == CAMERA_MODE_PREVIOUS )
    {
        if ( --m_nCameraMode < 0 )
            m_nCameraMode = CAMERA_MODE_COUNT - 1;
    }
    else if ( nMode < CAMERA_MODE_COUNT )
    {
        m_nCameraMode = nMode;
    }
    SetCameraMode(m_nCameraMode);
}

// 0x780EE0
void CGInterface::OnTargetChanged(DWORD dwTargetId)
{
    m_dwSelectedObjectId = dwTargetId;
    static_cast<CIFTargetWindow*>(m_windows.FindValueByKey(WND_TARGET, true))->SetTarget(dwTargetId);
    static_cast<CIFQuickPartyWnd*>(m_windows.FindValueByKey(CONTROL_QUICK_PARTY, true))->m_dwTargetGid = dwTargetId;   // inline 0x6D9610
    // The dead local player selected: the revive box (unless a timed box or one of its kind is open).
    if ( dwTargetId == g_dwLocalPlayerGID && !CIFTimeDrivenWnd::s_pInstance && !(g_pLocalPlayer->m_wActiveStates & 1)
         && !m_msgBoxManager.HasMessageBox(MSGBOX_REVIVE) )
    {
        m_msgBoxManager.CreateMessageBox(g_pCGInterface, MSGBOX_REVIVE, g_pCGInterface->m_by648, g_dwLocalPlayerGID,
                                         LWString(L""));
    }
}

// 0x781120
void CGInterface::SetFortressReviveCount(int nCount)
{
    KillTimer(TIMER_FORTRESS_REVIVE);
    AddTimer(TIMER_FORTRESS_REVIVE, 1000);
    m_dwCountdownValue = nCount;
    wchar_t szText[256];
    swprintf_s(szText, 256, g_TextStringManager.GetText(L"UIIT_MSG_FORT_REVIVE_COUNT")->c_str(), nCount);
    const LWString strText(szText);
    ShowNotificationIfNonEmpty(&strText);
}

// 0x781250
void CGInterface::StartGuildWarEndCountdown(BYTE bySeconds)
{
    KillTimer(TIMER_GUILD_WAR_END);
    AddTimer(TIMER_GUILD_WAR_END, 1000);
    m_bTimer13Active = bySeconds;
    wchar_t szText[256];
    swprintf_s(szText, 256, g_TextStringManager.GetText(L"UIIT_MSG_GUILDWAR_END_COUNTDOWN")->c_str(), bySeconds);
    const LWString strText(szText);
    ShowNotificationIfNonEmpty(&strText);
}

// 0x783610
void CGInterface::TranslateCameraTarget(const D3DXVECTOR3* pOffset)
{
    if ( !g_pLocalPlayer )
        return;
    const WORD wRegionId = g_pLocalPlayer->m_wRegionId;
    m_afFollowLookAt[0] += pOffset->x;
    m_afFollowLookAt[1] += pOffset->y;
    m_afFollowLookAt[2] += pOffset->z;
    m_pCameraWorking->OffsetPositions(&pOffset->x);
    CIFRegionView* pRegionView = static_cast<CIFRegionView*>(m_windows.FindValueByKey(WND_REGION_VIEW, true));
    if ( wRegionId && !pRegionView->IsRegionTitleShown(wRegionId) )
    {
        pRegionView->UpdateRegionTitle(wRegionId);
        pRegionView->SetFadeMode(0, 255, 0.5f, 0.0f, 1);
    }
}

// 0x7851E0 (index ClearInterfaceOwnedTree)
void CGInterface::ClearOwnedData()
{
    for ( LMap<DWORD, void*>::Type::iterator it = m_mapOwnedData.begin(); it != m_mapOwnedData.end(); ++it )
        free(it->second);
    m_mapOwnedData.clear();
}

// 0x788180
void CGInterface::LeaveGame()
{
    SaveWindowPositions();
    CommunityBlockWnd()->SavePermanentList();   // 0x7779C0
    KillTimer(TIMER_LOGOUT_COUNTDOWN);
    SetBaseValue(CURSOR_DEFAULT_GAME);
    if ( m_bCountdownActive )
        CloseInterfaceWindows();
    if ( m_bCountdownActive == 1 )
    {
        g_pMainFrame->SetNextProcess(&g_CPSQuitRuntimeClass);
    }
    else if ( m_bCountdownActive == 2 )
    {
        // Back to the title: a new session to the last server.
        if ( !g_pClientNet->Reconnect() )
        {
            g_Game.CGame::SetNextProcess(&g_CPSQuitRuntimeClass);
            return;   // the countdown stays set (as the original)
        }
        g_nOuterScreenFlag = 0;
        g_Game.CGame::SetNextProcess(&g_CPSTitleRuntimeClass);
        static_cast<CPSOuterInterface*>(g_pMainFrame->m_pNextProcess)->m_nEntryMode = ENTRY_MODE_TITLE;
        DestroyBattleArena();
        DestroyWindow520();
        DestroyWindow521();
        DestroyWindow522();
    }
    m_dwCountdownDeadline = 0x7FFFFFFF;
    m_bCountdownActive = 0;
}

// 0x788FB0
void CGInterface::RemoveTargetHighlights(DWORD dwKeepId)
{
    LList<DWORD>::Type::iterator it = m_listTargetHighlights.begin();
    while ( it != m_listTargetHighlights.end() )
    {
        CIEntity* pEntity = NULL;
        if ( *it != dwKeepId )
        {
            LMap<DWORD, CIEntity*>::Type::iterator itEntity = g_pEntityManager->m_mapActive.find(*it);
            if ( itEntity != g_pEntityManager->m_mapActive.end() )
                pEntity = itEntity->second;
        }
        if ( !pEntity )
        {
            ++it;
            continue;
        }
        if ( g_pEntityManager->FindEntity(pEntity->m_dwEntityId) )
            g_pEntityManager->DeferEntityRemoval(pEntity);
        it = m_listTargetHighlights.erase(it);
    }
}

// 0x78AE00
BOOL CGInterface::HandleTargetingKeyUp(int nChar, int nRepCnt, DWORD dwFlags)
{
    if ( !m_nTargetingMode )
        return FALSE;
    if ( TranslateHotkeyToCommand(&nChar, &dwFlags) != -1 || nChar != VK_ESCAPE )
        return TRUE;
    // Escape ends the targeting; the item and skill modes also drop the marker.
    switch ( m_nTargetingMode )
    {
    case 1:
    case 4:
        g_pCGInterface->m_nTargetingContext = -1;   // inline 0x7792B0
        g_pCGInterface->m_pSelectionDecal->m_bShown = FALSE;
        g_pCGInterface->m_pSelectionDecal->m_dwTrackedGID = 0;
        SetTargetingMode(0);
        break;
    case 2:
        g_pCGInterface->ClearTargetHighlights();
        SetTargetingMode(0);
        break;
    default:
        SetTargetingMode(0);
        break;
    }
    return TRUE;
}

// 0x78B660 (message map: WM_CHAR)
int CGInterface::OnChar(int nChar, int nRepCnt, DWORD dwFlags)
{
    if ( m_bInputLock == 1 )
        return 1;
    if ( m_nTargetingMode )
        return HandleTargetingKeyUp(nChar, nRepCnt, dwFlags);
    CIFConsole* pConsole = static_cast<CIFConsole*>(g_Game.m_pConsole);
    if ( nChar == KEY_CONSOLE )
        pConsole->ToggleConsole(1);
    if ( TranslateHotkeyToCommand(&nChar, &dwFlags) == -1 )
    {
        if ( nChar == VK_RETURN )
        {
            if ( !static_cast<CIFConsole*>(g_Game.m_pConsole)->FocusInputEdit() )
                static_cast<CIFChatViewer*>(m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true))->FocusInput();
        }
        else if ( nChar == VK_ESCAPE )
        {
            HandleEscape();
        }
    }
    return 1;
}

// 0x78B710 (index ClearItemListReturn)
LList<CSOItem*>::Type CGInterface::GetTransientItemList()
{
    return m_listTransientItems;
}

// 0x78D900
void CGInterface::AddTransientEffect(BYTE byIndex, const CSOItem* pItem, WORD wQuantity)
{
    // With byIndex 0xFF no buy-back copy is kept (the original made one and leaked it).
    if ( byIndex == kTransientNoList )
        return;
    SBuybackItem* pEntry = new SBuybackItem;   // operator new(0x1E0) + the CSOItem constructor 0x8BEF90
    *static_cast<CSOItem*>(pEntry) = *pItem;   // 0x579DA0
    pEntry->wQuantity = wQuantity;
    pEntry->dwParam1 = 0;
    pEntry->dwParam2 = 0;
    if ( m_listTransientItems.size() >= TRANSIENT_ITEM_MAX )
    {
        delete m_listTransientItems.front();   // ~CSOItem + free
        m_listTransientItems.pop_front();
    }
    m_listTransientItems.push_back(pEntry);
}

// 0x78E5D0
void CGInterface::CancelTargetMenuAction()
{
    if ( m_nCursorOverride == 174 || m_nCursorOverride == 175 )
    {
        CNIFEnchantWnd* pEnchant = static_cast<CNIFEnchantWnd*>(g_NInterfaceResource.GetInterface(NIF_ENCHANT));
        static_cast<CNIFSocketWnd*>(pEnchant->m_pSocketWnd)->CancelOperation();
    }
}

// 0x78EAE0
BOOL CGInterface::CanCycleToTarget(CICharactor* pTarget)
{
    if ( !g_pLocalPlayer )
        return FALSE;
    if ( pTarget->m_dwGID == m_dwSelectedObjectId || !(pTarget->m_wActiveStates & 1) )
        return FALSE;
    if ( g_GlobalDataManager.IsFortressWarActive(g_pLocalPlayer->QuerySiegeFortress()) )
    {
        // In a fortress war: a player of another guild that is no alliance guild.
        SGuildRecord* pOwnGuild = g_pLocalPlayer->GetGuild();
        if ( !pOwnGuild )
            return FALSE;
        SGuildRecord* pTargetGuild = static_cast<CICUser*>(pTarget)->GetGuild();
        if ( !pTargetGuild )
            return FALSE;
        if ( pOwnGuild->dwGuildId == pTargetGuild->dwGuildId
             || g_charDependentData.IsAllianceGuild(pTargetGuild->dwGuildId) )
            return FALSE;
    }
    else if ( pTarget->m_dwGID == g_pLocalPlayer->m_dwGID || !pTarget->CanAttack(0) )
    {
        return FALSE;
    }
    return TRUE;
}

// 0x78F7C0
void CGInterface::RequestStopMovement()
{
    // The time of the last request (0xEEC034).
    static DWORD s_dwLastRequest;

    if ( !(g_pLocalMovementOwner->m_wActiveStates & 4) )
        return;
    if ( g_dwFrameTime - s_dwLastRequest < STOP_REQUEST_INTERVAL || IsActionLocked() )
        return;
    const BYTE byAction = kActionCancel;
    SetActionFlag(1);
    if ( BeginNetRequest(kOpPlayerAction, FALSE) )
    {
        CMsgStreamBuffer msg(kOpPlayerAction);
        msg.BeginWrite();
        msg << byAction;
        msg.BeginRead();
        SendNetMessage(&msg);
    }
    s_dwLastRequest = g_dwFrameTime;
}

namespace
{
    const WORD  kStateSitting          = 0x0040;   // CICharactor::m_wActiveStates bit of state 6
    const WORD  kStateMoving           = 0x0200;   // state 9: the character walks
    const DWORD TIMER_HEADING_MOVE     = 7;        // the move along a heading (also the arrow keys)
    const DWORD HEADING_MOVE_PERIOD_MS = 500;
    const float HEADING_RESEND_ANGLE   = 0.08726646f;   // 5 degrees

    // The CIObject region place (+0x74 .. +0x8B) as a NavPlace.
    NavPlace GetObjectPlace(const CIObject* pObject)
    {
        NavPlace place;
        place.dw00      = pObject->m_dwUnknown74;
        place.dw04      = pObject->m_dwUnknown78;
        place.wRegionID = pObject->m_wRegionId;
        place.w0A       = pObject->m_wPad7E;
        place.x         = pObject->m_vLocalPos.x;
        place.y         = pObject->m_vLocalPos.y;
        place.z         = pObject->m_vLocalPos.z;
        return place;
    }
}

// 0x78F8D0
void CGInterface::MovePlayerFromMouse(const MSG* pMsg, BYTE bTarget, BYTE byArrivalAction)
{
    if ( IsUiBlockingInput(FALSE) )
        return;

    if ( m_by620 && !IsActionLocked() )
    {
        // stop the current action first
        const BYTE byAction = kActionCancel;
        SetActionFlag(1);
        if ( BeginNetRequest(kOpPlayerAction, FALSE) )
        {
            CMsgStreamBuffer msg(kOpPlayerAction);
            msg.BeginWrite();
            msg << byAction;
            msg.BeginRead();
            SendNetMessage(&msg);
        }
    }
    if ( m_bCountdownActive )
        g_InterfaceNetSender.SendRestartCancel();

    // a sitting player stands up first
    if ( g_pLocalPlayer->m_wActiveStates & kStateSitting )
    {
        g_pLocalPlayer->RequestSitToggle();
        return;
    }
    CICharactor* pMover = g_pLocalPlayer;
    if ( g_pLocalPlayer->GetRideObject() )
        pMover = g_pLocalPlayer->GetRideObject();

    if ( bTarget )
    {
        KillTimer(TIMER_HEADING_MOVE);
        m_navDeadreckon.ApproachTarget(m_dw634, m_f63C, m_f638, byArrivalAction);
        return;
    }

    D3DXVECTOR3 vNear;
    D3DXVECTOR3 vFar;
    ScreenToWorldRay(pMsg->pt.x, pMsg->pt.y, &vNear.x, &vFar.x);
    const D3DXVECTOR3 vDirection = vFar - vNear;

    const NavPlace place = GetObjectPlace(pMover);
    WORD        wHitRegion;
    D3DXVECTOR3 vHit;
    if ( g_World.IntersectWorldSegment(&place, vNear, vDirection, &wHitRegion, &vHit) )
    {
        // the ground was clicked: walk there
        KillTimer(TIMER_HEADING_MOVE);
        const Vector3 vDestination = { vHit.x, vHit.y, vHit.z };
        m_navDeadreckon.MoveToPosition(&wHitRegion, &vDestination);
        return;
    }

    // the sky was clicked: walk along the X-Z direction of the ray
    Vector3 vHeading = { vDirection.x, 0.0f, vDirection.z };
    vHeading.Normalize();
    float fHeading = pMover->m_fYaw;
    HeadingFromVector(&vHeading, &fHeading);
    if ( !(pMover->m_wActiveStates & kStateMoving)
         || pMover->m_movement.byMode == SMovementCtl::MODE_TO_POSITION
         || fabs(pMover->m_fYaw - fHeading) > HEADING_RESEND_ANGLE )
    {
        m_navDeadreckon.SendHeading(fHeading, 1);
        AddTimer(TIMER_HEADING_MOVE, HEADING_MOVE_PERIOD_MS);
    }
}


namespace
{
    const int   WND_STALL_NETWORK_150      = 150;   // m_windows key (CloseInterfaceWindows)
    const int   WND_OPEN_MARKET_190        = 190;
    const int   WND_OPEN_MARKET_197        = 197;
    const float CAMERA_NEAR_CLEARANCE      = 5.0f;  // UpdateCameraCollision
}


namespace
{
    const DWORD NIF_GUILD_INTRO            = 185;
    const DWORD NIF_GUILD_GP               = 186;
    const DWORD NIF_COLLECTION             = 210;
    const DWORD NIF_SUMMON_PARTY_USER      = 214;
    const DWORD NIF_EVENT_WORD             = 178;
    const DWORD TIMER_CURSOR_PICK          = 1;     // OnTimer: the cursor follows the object under the mouse
    const DWORD TIMER_MESSAGE_TIP          = 2;     // the next tip line
    const DWORD TIMER_SLOT_FRAME           = 3;     // the slot animation frame (0..16)
    const DWORD TIMER_SECOND               = 12;    // the once-a-second refreshes
    const DWORD CURSOR_PICK_PERIOD_MS      = 250;
    const DWORD MESSAGE_TIP_PERIOD_MS      = 60000;
    const DWORD SLOT_FRAME_PERIOD_MS       = 80;
    const DWORD SECOND_PERIOD_MS           = 1000;
    const float SELECTION_DECAL_SIZE       = 12.0f;
    const int   ACTION_ICON_SIT            = 0;     // CIFAction / CNIFUnderMenuBar action icon events
    const int   ACTION_ICON_WALK           = 3;
    const BYTE  SETTINGS_KIND_QUICK_SLOTS  = 0;     // request 0x7158 {kind, value}
    const BYTE  QUICK_SLOTS_RESET          = 7;
    const WORD  kOpClientSettings          = 0x7158;
    const int   CONTROL_EVENT_GATE         = 30000; // CIFEventGate (event interface 0)
    const int   CONTROL_EVENT_GATE_ACCOUNT = 30005; // CIFEventGate (event interface 1, account flag 1)
    const int   CONTROL_MALL_NOTIFY        = 30007; // CIFMallNotifyWnd
    const BYTE  BEGINNER_GUIDE_MAX_LEVEL   = 40;    // below it the beginner guide icon shows
    const int   UNDER_BAR_BOTTOM_MARGIN    = 68;
    const int   UNDER_BAR_WIDTH            = 800;
    const int   CHAT_VIEWER_LEFT           = 2;
    const int   DEFAULT_QUICK_SLOT_COUNT   = 4;

    // 0x00EBE248: the quick-bar slots a reset character starts with.
    struct SDefaultQuickSlot
    {
        BYTE  byIndex;
        BYTE  bySubKind;
        DWORD dwData;
    };
    const SDefaultQuickSlot s_aDefaultQuickSlots[DEFAULT_QUICK_SLOT_COUNT] =
    {
        { 1, 0x4A, 0x640003EA },
        { 2, 0x4A, 0x640003F0 },
        { 3, 0x4A, 0x640003EE },
        { 4, 0x4A, 0x640003F8 },
    };
}

// 0x786F30 (CPSMission, when the game world is entered)
void CGInterface::InitializeGameWindows()
{
    m_dwShownAbnormalMask = 0;
    m_pSkillRunTime->GetEntries().clear();

    // The equipment and inventory panels show the local player's items.
    CIFEquipment* pEquipment = GetMainPopup()->GetEquipment();
    pEquipment->UpdateCharacterPreview();
    pEquipment->ClearEquipment();
    for ( int nSlot = 0; nSlot < CICPlayer::EQUIP_SLOT_COUNT; ++nSlot )
        pEquipment->UpdateEquipSlot(nSlot, &g_pLocalPlayer->m_aEquipItems[g_pLocalPlayer->m_abyEquipSlotIndex[nSlot]]);
    GetMainPopup()->GetInventory()->RefreshInventory();
    pEquipment->RefreshAvatarEquipment();

    // The NIF panels; the hidden ones are created once.
    g_NInterfaceResource.LoadInterfaceFile("res_ui\\nifundermenubar.2dt", this, false);
    g_NInterfaceResource.LoadInterfaceFile("res_ui\\nifeventword.2dt", this, false);
    if ( !g_NInterfaceResource.GetInterface(NIF_COMMUNITY) )
        g_NInterfaceResource.LoadInterfaceFile("res_ui\\guild.2dt", this, false);
    if ( !g_NInterfaceResource.GetInterface(NIF_QUEST_LIST) )
        g_NInterfaceResource.LoadInterfaceFile("res_ui\\questlist.2dt", this, false);
    if ( !g_NInterfaceResource.GetInterface(NIF_OPEN_MARKET_WND) )
        g_NInterfaceResource.LoadInterfaceFile("res_ui\\open_market_main.2dt", this, false);
    if ( !g_NInterfaceResource.GetInterface(NIF_GUILD_INTRO) )
    {
        g_NInterfaceResource.LoadInterfaceFile("res_ui\\guild_intro.2dt", this, false);
        g_NInterfaceResource.GetInterface(NIF_GUILD_INTRO)->SetVisible(FALSE);
    }
    if ( !g_NInterfaceResource.GetInterface(NIF_GUILD_GP) )
    {
        g_NInterfaceResource.LoadInterfaceFile("res_ui\\guild_gp.2dt", this, false);
        g_NInterfaceResource.GetInterface(NIF_GUILD_GP)->SetVisible(FALSE);
    }
    if ( !g_NInterfaceResource.GetInterface(NIF_COLLECTION) )
    {
        g_NInterfaceResource.LoadInterfaceFile("res_ui\\nifcollectionwnd.2dt", this, false);
        g_NInterfaceResource.GetInterface(NIF_COLLECTION)->SetVisible(FALSE);
    }
    if ( !g_NInterfaceResource.GetInterface(NIF_SUMMON_PARTY_USER) )
    {
        g_NInterfaceResource.LoadInterfaceFile("res_ui\\nifsummonpartyuserwnd.2dt", this, false);
        g_NInterfaceResource.GetInterface(NIF_SUMMON_PARTY_USER)->SetVisible(FALSE);
    }
    // The quests tracked before the world was entered go into the mini quest list.
    if ( !m_vecTrackedQuestIds.empty() )
    {
        static_cast<CNIFMiniQuestWnd*>(g_NInterfaceResource.LoadInterfaceFile("res_ui\\questminilist.2dt", this, false))
            ->AddTrackedQuests(m_vecTrackedQuestIds);
        m_vecTrackedQuestIds.clear();
    }
    ToggleExtQuickSlotWnd(1);

    // The under menu bar sits at the bottom centre, the chat viewer above it at the left.
    const int nScreenWidth = GetCurrentDisplayConfig()->nScreenWidth;
    const int nScreenHeight = GetCurrentDisplayConfig()->nScreenHeight;
    g_NInterfaceResource.GetInterface(NIF_UNDER_MENU_BAR)->MoveTo((nScreenWidth - UNDER_BAR_WIDTH) / 2,
                                                                  nScreenHeight - UNDER_BAR_BOTTOM_MARGIN);
    SIZE sizeUnderBar;
    g_NInterfaceResource.GetInterface(NIF_UNDER_MENU_BAR)->GetSize(&sizeUnderBar);
    SIZE sizeChat;
    m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true)->GetSize(&sizeChat);
    static_cast<CIFWnd*>(m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true))
        ->MoveTo(CHAT_VIEWER_LEFT, nScreenHeight - sizeUnderBar.cy - sizeChat.cy);

    static_cast<CNIFEventWord*>(g_NInterfaceResource.GetInterface(NIF_EVENT_WORD))->RebuildFromInventory();
    SetFocusWindow();
    CommunityBlockWnd()->LoadPermanentList();   // 0x7779A0
    AddTimer(TIMER_CURSOR_PICK, CURSOR_PICK_PERIOD_MS);
    AddTimer(TIMER_MESSAGE_TIP, MESSAGE_TIP_PERIOD_MS);
    AddTimer(TIMER_SLOT_FRAME, SLOT_FRAME_PERIOD_MS);
    AddTimer(TIMER_SECOND, SECOND_PERIOD_MS);
    RefreshQuickSlotBar();
    HideWnd34AndRefreshEquipState();

    // The selection marker under the selected object.
    m_pSelectionDecal = static_cast<CIODecal*>(g_pEntityManager->CreateEntity(&g_CIODecalRuntimeClass, NULL));
    m_pSelectionDecal->m_fSize = SELECTION_DECAL_SIZE;
    m_pSelectionDecal->SetTextureSlot(0, "effect\\select_01.ddj");
    m_pSelectionDecal->SetTextureSlot(1, "effect\\select_02.ddj");
    m_pSelectionDecal->SetTextureSlot(2, "effect\\select_03.ddj");
    m_pSelectionDecal->SetTextureSlot(3, "effect\\select_04.ddj");
    SetSelectedTarget(NULL);
    HideMainPopupWindows();
    m_dw644 = 0;
    SetVisible(TRUE);
    RequestHeadReorder();
    m_windows.FindValueByKey(WND_NPC, true)->SetVisible(FALSE);
    m_navDeadreckon.ClearPendingTarget();

    // The local player's own token buffs get their icons back.
    CIFMagicStateBoard* pStateBoard = static_cast<CIFMagicStateBoard*>(m_windows.FindValueByKey(WND_MAGIC_STATE_22, true));
    LList<SBuffToken>::Type& listBuffs = g_pLocalPlayer->m_listBuffTokens;
    for ( LList<SBuffToken>::Type::iterator it = listBuffs.begin(); it != listBuffs.end(); ++it )
        pStateBoard->AddSkillState(it->dwSkillId, it->dwToken, 0, 0, it->dwUnused, LString(""), 0);

    GetMainPopup()->GetActionWnd()->SetActionIcon(ACTION_ICON_WALK);
    GetMainPopup()->GetActionWnd()->SetActionIcon(ACTION_ICON_SIT);
    GetUnderMenuBar()->UpdateActionShortcutIcons(ACTION_ICON_WALK);
    GetUnderMenuBar()->UpdateActionShortcutIcons(ACTION_ICON_SIT);
    m_pAutoPotion->ApplyPackedSettings(g_wPlayerUnknownEF1B70, g_wPlayerUnknownEF1B72, g_wPlayerUnknownEF1B74,
                                       g_byPlayerUnknownEF1B76);
    // The server dropped the quick-bar list: tell it the bar was reset.
    if ( g_bPendingQuickSlotsDiscarded )
    {
        const BYTE byKind = SETTINGS_KIND_QUICK_SLOTS;
        const BYTE byValue = QUICK_SLOTS_RESET;
        if ( BeginNetRequest(kOpClientSettings, FALSE) )
        {
            CMsgStreamBuffer msg(kOpClientSettings);
            msg.BeginWrite();
            msg << byKind << byValue;
            msg.BeginRead();
            SendNetMessage(&msg);
        }
    }

    CIFRegionView* pRegionView = static_cast<CIFRegionView*>(m_windows.FindValueByKey(WND_REGION_VIEW, true));
    const WORD wRegionId = g_pLocalPlayer->m_wRegionId;
    if ( !wRegionId )
        return;
    if ( !pRegionView->IsRegionTitleShown(wRegionId) )
    {
        pRegionView->UpdateRegionTitle(wRegionId);
        pRegionView->SetFadeMode(0, 255, 0.5f, 0.0f, 1);
    }
    m_pSkillRunTime->ResetSkillCounts();

    // The event gates and the mall notice, created once.
    if ( !m_bEventGatesCreated )
    {
        RECT rcGate = { 0, 0, 540, 232 };
        static_cast<CIFEventGate*>(CGWnd::CreateWnd(this, &g_CIFEventGateRuntimeClass, &rcGate, CONTROL_EVENT_GATE, 0))
            ->LoadEventInterface(0);
        RECT rcNotify = { 0, 0, 232, 188 };
        CIFWnd* pNotify = static_cast<CIFWnd*>(CGWnd::CreateWnd(this, &g_CIFMallNotifyWndRuntimeClass, &rcNotify,
                                                                CONTROL_MALL_NOTIFY, 0));
        CTextBoard* pBoard = pNotify;
        pBoard->SetPrimaryTextureName(LString("interface\\mall\\mall_communicate.ddj"), 0, 0);   // slot 13
        if ( g_pLocalPlayer && g_pLocalPlayer->GetAccountFlag1() )
        {
            static_cast<CIFEventGate*>(CGWnd::CreateWnd(this, &g_CIFEventGateRuntimeClass, &rcGate,
                                                        CONTROL_EVENT_GATE_ACCOUNT, 0))->LoadEventInterface(1);
        }
        m_bEventGatesCreated = 1;
    }
    g_GlobalDataManager.RequestActionGuide1();
    g_GlobalDataManager.RequestActionGuide4();
    if ( !g_charDependentData.HasTrainingCamp() && g_pLocalPlayer->m_byLevel < BEGINNER_GUIDE_MAX_LEVEL )
        g_pCGInterface->ShowBeginnerGuideIcon();

    // A reset character gets the default quick-bar slots (each one saved to the server).
    if ( g_pLocalPlayer->m_byUnknown20D9 )
    {
        for ( BYTE bySaved = 0; bySaved < DEFAULT_QUICK_SLOT_COUNT; )
        {
            const SDefaultQuickSlot& slot = s_aDefaultQuickSlots[bySaved];
            GetUnderMenuBar()->SetQuickSlotData(slot.byIndex, slot.bySubKind, slot.dwData);
            ++bySaved;
            GetUnderMenuBar()->SendQuickSlotSave(bySaved);
        }
        GetUnderMenuBar();   // 0x777F10: the lookup, then an empty call on it
    }
    m_windows.FindValueByKey(WND_EQUIP_STATE_IMG, true)->SetVisible(TRUE);
    static_cast<CNIFWorldMap*>(GetWorldMapWnd())->SetAutoMove(1);
    if ( CIFTimeDrivenWnd::s_pInstance )
        static_cast<CIFWnd*>(CIFTimeDrivenWnd::s_pInstance)->CloseWindow();   // slot 43
    m_windows.FindValueByKey(WND_DELAY_GAUGE, true)->RequestHeadReorder();
}

// 0x787860
void CGInterface::CloseInterfaceWindows()
{
    PlayEventMusic(-1, NULL);
    g_pSoundBody->SelectEnvironmentSoundSet(NULL);

    // The storage windows of the NPC window lose their data.
    CIF_NPCWindow* pNpcWindow = static_cast<CIF_NPCWindow*>(GetNpcWindow());
    LMap<WORD, LWString>::Type& mapServers = g_GlobalDataManager.m_map4F0;   // 0x8CB930 inlined
    for ( LMap<WORD, LWString>::Type::iterator it = mapServers.begin(); it != mapServers.end(); ++it )
    {
        if ( CIFStorageRoom* pStorage = static_cast<CIFStorageRoom*>(pNpcWindow->FindStorageWindow(it->first)) )
            pStorage->m_bActive = 0;   // inline 0x6CC050
    }

    OnEscapeCloseWnds();
    static_cast<CIFMagicStateBoard*>(m_windows.FindValueByKey(WND_MAGIC_STATE_22, true))->ClearMagicStates(0);
    static_cast<CIFDelayGaugeBoard*>(m_windows.FindValueByKey(WND_DELAY_GAUGE, true))->ClearDelays();
    static_cast<CIFPlayerMiniInfo*>(m_windows.FindValueByKey(WND_PLAYER_MINI_INFO, true))->StopHwanAnimation();
    ToggleCOSWnd(0, 0, 0);
    ToggleExtQuickSlotWnd(0);
    if ( g_NInterfaceResource.GetInterface(NIF_MINI_QUEST) )
        static_cast<CNIFMiniQuestWnd*>(g_NInterfaceResource.GetInterface(NIF_MINI_QUEST))->GetTrackedQuestIds(m_vecTrackedQuestIds);
    m_bDragMoved = 0;
    g_pControler->ShowCursor(true);
    static_cast<CIFStorageRoom*>(m_windows.FindValueByKey(WND_STORAGE, true))->m_bActive = 0;   // inline 0x6CC050
    if ( GetNewItemMallWnd() )
        ToggleNewItemMallWnd(0);
    if ( m_windows.FindValueByKey(WND_STALL, true) )   // inlined 0x778A30
        ToggleStallWnd(0);
    if ( m_windows.FindValueByKey(WND_AUTO_POTION, true) )
        ToggleAutoPotionWnd(0);
    if ( GetExtQuickSlotWnd() )
        static_cast<CIFExtQuickSlot*>(GetExtQuickSlotWnd())->ClearLinkedSlotTextures();
    if ( m_windows.FindValueByKey(WND_PARTY_MATCH, true) )
        TogglePartyMatchWnd(0);
    if ( m_windows.FindValueByKey(WND_STALL_NETWORK_150, true) )
        ToggleStallNetworkWnd(0);
    if ( m_windows.FindValueByKey(WND_GHACHA, true) )
        ToggleGhachaWindow(0);
    if ( m_windows.FindValueByKey(WND_MENTOR_MATCH, true) )
        ToggleMentorMatchWnd(0);
    if ( GetMainPopup()->GetInventory() )
    {
        GetMainPopup()->GetInventory()->ShowBuyConfirmation(0);
        GetMainPopup()->GetInventory()->DestroyItemDialog();
    }
    g_pCGInterface->m_pItemReuseDelay->RemovePersistentDelays();
    if ( m_windows.FindValueByKey(WND_GRANT_MAGIC_ATTRIBUTE, true) )   // inlined 0x7998C0
        ToggleGrantMagicAttributeWnd(0);
    SetVisible(0);
    static_cast<CIFCOSManager*>(GetCosManagerWnd())->ClearCOSInterfaces();
    if ( CIFTimeDrivenWnd::s_pInstance )
        static_cast<CIFWnd*>(CIFTimeDrivenWnd::s_pInstance)->CloseWindow();
    g_DropItemManager.ClearAll();
    g_NInterfaceResource.ReconcileWindows();
    ClearOwnedData();
    if ( m_windows.FindValueByKey(WND_OPEN_MARKET_190, true) )
        ShowOpenMarketWindow(0);
    if ( m_windows.FindValueByKey(WND_OPEN_MARKET_197, true) )
        ShowOpenMarketRegistration(0);
}

// 0x7890C0 (index ClearPendingObjectList)
void CGInterface::ClearTargetHighlights()
{
    for ( LList<DWORD>::Type::iterator it = m_listTargetHighlights.begin(); it != m_listTargetHighlights.end(); ++it )
    {
        CIEntity* pEntity = g_pEntityManager->FindEntity(*it);
        if ( pEntity && g_pEntityManager->FindEntity(pEntity->m_dwEntityId) )
            g_pEntityManager->DeferEntityRemoval(pEntity);
    }
    m_listTargetHighlights.clear();
}

// 0x78DEF0
void CGInterface::UpdateCameraCollision(BYTE /*bUnused*/)
{
    if ( m_bCameraFlag3CD || m_bCameraFlag3CE )
        return;
    if ( m_by3CC != 1 )
    {
        m_by3F4 = 0;
        m_f3F8 = m_fCameraZoom;
        return;
    }
    // The ray from the look-at point back to the eye at the wheel distance: a hit pulls the camera in.
    SGFXCamera& camera = g_pMainFrame->m_Camera;
    camera.UpdatePose(NULL);
    D3DXVECTOR3 vBack = camera.vEye - camera.vLookAt;
    D3DXVec3Normalize(&vBack, &vBack);   // Vector3::Normalize 0x410CD0
    const D3DXVECTOR3 vFar = camera.vLookAt + vBack * m_fCameraZoom;
    const D3DXVECTOR3 vNear = camera.vLookAt + vBack * CAMERA_NEAR_CLEARANCE;
    D3DXVECTOR3 vHit;
    if ( g_World.IntersectVisibleWorld(&vNear, &vFar, &vHit, 1) )
    {
        const D3DXVECTOR3 vToHit = camera.vLookAt - vHit;
        const float fDistance = D3DXVec3Length(&vToHit) - CAMERA_NEAR_CLEARANCE;   // Vector3::Length 0x4109F0
        camera.fDistance = fDistance;
        m_by3F4 = 1;
        m_f3F8 = fDistance;
    }
    else
    {
        m_f3F8 = m_fCameraZoom;
        m_by3F4 = 0;
    }
}

// --- the per-frame update, the key-up path, the practice boxes, the abnormal states (C_CGInterface_1) ---

// 0x00EBE368 (initially 0.2): the step of the debug camera keys (NumPad 1..4 while m_bCameraFlag3CE).
float g_fDebugCameraStep = 0.2f;
// 0x00EEF5F4 / 0x00EEF5F5: held hotkeys 'V' (only some characters are drawn) / 'Z' (the item names show);
// set by OnKeyDown, cleared by OnKeyUp and when the interface loses the focus.
BYTE g_bCaptureMode = 0;
BYTE g_bShowItemNames = 0;

namespace
{
    const DWORD TIMER_FR_PVP_FIRST         = 27;    // 27 .. 31: the free-PVP cape timers
    const DWORD TIMER_FR_PVP_LAST          = 31;
    const BYTE  NAME_FLAG_MASK_PVP_CAPE    = 0x08;  // CICUser name effect bit dropped without a cape
    const BYTE  NAME_FLAG_MURDERER         = 0x04;
    const BYTE  NAME_FLAG_HOSTILE          = 0x02;
    const BYTE  PVP_CAPE_NONE              = 0xFF;
    const int   EFFECT_MURDERER            = (int)0x80000028;
    const int   EFFECT_HOSTILE             = (int)0x8000001E;
    const int   EFFECT_PVP_CAPE_RED        = (int)0x8000002C;   // + cape - 1 (red, gray, blue, white, yellow)
    const BYTE  VISIBILITY_HIDDEN          = 4;     // CICharactor::m_byVisibilityMode values a Tab cycle skips
    const BYTE  VISIBILITY_6               = 6;
    const BYTE  VISIBILITY_7               = 7;
    const float FAR_DISTANCE               = 9.9999997e37f;
    const int   PRACTICE_BOX_SKILL         = 0;     // CreatePracticeBox kinds 0 / 3: the practice box
    const int   PRACTICE_BOX_SKILL_3       = 3;
    const int   PRACTICE_BOX_REMOVAL       = 1;     // 1 / 4: the removal box
    const int   PRACTICE_BOX_REMOVAL_4     = 4;
    const DWORD SLOT_KIND_INVENTORY        = 70;    // CIFSlotWithHelp::GetSlotKind
    const DWORD SLOT_KIND_EQUIPMENT        = 71;
    const int   TEXT_EQUIPMENT_NO_DROP     = 6253;
    const int   SYSMSG_TYPE_WARNING        = 5;
    const int   SYSMSG_TYPE_STATE          = 3;
    const int   ABNORMAL_STATE_COUNT       = 32;
    const DWORD TIMER_ARROW_FORWARD        = 7;     // KillTimer(7) (0x777BA0)
    const BYTE  MOVE_FLAG_FORWARD          = 1;     // CNavigationDeadreckon::ClearMovementFlags
    const BYTE  MOVE_FLAG_BACKWARD         = 2;
    const BYTE  MOVE_FLAG_TURN_LEFT        = 16;
    const BYTE  MOVE_FLAG_TURN_RIGHT       = 32;
    const int   COMMAND_CAPTURE_MODE       = 'V';   // TranslateHotkeyToCommand results
    const int   COMMAND_ITEM_NAMES         = 'Z';

    // 0x78DA50 (free, index UpdateAxisVelocity): one axis of the debug camera: the velocity grows
    // towards 1 while only bPositive is held, towards -1 while only bNegative is held, and falls back to
    // 0 while neither is (both: unchanged); two velocity units per second.
    float UpdateAxisVelocity(BYTE bPositive, BYTE bNegative, float fVelocity)
    {
        const float fStep = g_fElapsedTime + g_fElapsedTime;
        if ( bPositive )
        {
            if ( bNegative )
                return fVelocity;
            fVelocity += fStep;
            return fVelocity >= 1.0f ? 1.0f : fVelocity;
        }
        if ( bNegative )
        {
            fVelocity -= fStep;
            return fVelocity <= -1.0f ? -1.0f : fVelocity;
        }
        if ( fVelocity > 0.0f )
        {
            fVelocity -= fStep;
            if ( fVelocity <= 0.0f )
                return 0.0f;
        }
        if ( fVelocity >= 0.0f )
            return fVelocity;
        fVelocity += fStep;
        return fVelocity >= 0.0f ? 0.0f : fVelocity;
    }

    // 0x78DC00 (free, index RotateVectorAroundYAxis): vVector turned by fYaw around the y axis.
    D3DXVECTOR3 RotateVectorAroundYAxis(float fYaw, D3DXVECTOR3 vVector)
    {
        D3DXMATRIX mRotation;
        D3DXMatrixRotationY(&mRotation, fYaw);
        D3DXVECTOR4 vResult;
        D3DXVec3Transform(&vResult, &vVector, &mRotation);
        return D3DXVECTOR3(vResult.x, vResult.y, vResult.z);
    }
}

// 0x7796D0
void CGInterface::RefreshPlayerActionState(int bShowEffect)
{
    for ( DWORD dwTimer = TIMER_FR_PVP_FIRST; dwTimer <= TIMER_FR_PVP_LAST; ++dwTimer )
        KillTimer(dwTimer);

    // The free-PVP cape boxes: all unchecked and enabled, no cape asked for.
    CNIFFreeBattlePvpSlot* pCapes = NULL;
    if ( GetFrPvpWnd() && GetFrPvpWnd()->GetCapeButtons() )
    {
        pCapes = GetFrPvpWnd()->GetCapeButtons();
        pCapes->m_bCapeTakenOff = FALSE;   // inline 0x5A5430
        pCapes->SetCapeChecksEnabled(1);
        for ( int nCape = 1; nCape <= CNIFFreeBattlePvpSlot::CAPE_COUNT; ++nCape )
            pCapes->SetCapeRequested(nCape, FALSE);
        pCapes->SetRedCapeChecked(0);
        pCapes->SetGrayCapeChecked(0);
        pCapes->SetBlueCapeChecked(0);
        pCapes->SetWhiteCapeChecked(0);
        pCapes->SetYellowCapeChecked(0);
    }

    const BYTE byNameEffects = g_pLocalPlayer->GetNameEffects();
    const BYTE byCape = g_pLocalPlayer->GetPvpCape();
    if ( byCape == PVP_CAPE_NONE || byCape == 0 )
    {
        // No cape: the name effects without the cape bit (the original re-tests the hostile and name
        // bits against the player's own without changing them).
        const BYTE byFlags = (BYTE)(byNameEffects & ~NAME_FLAG_MASK_PVP_CAPE);
        g_pLocalPlayer->ApplyHostileAndNameFlags(byFlags);
        if ( byFlags & NAME_FLAG_MURDERER )
            g_pLocalPlayer->SetAttachedEffect(EFFECT_MURDERER);
        else if ( byFlags & NAME_FLAG_HOSTILE )
            g_pLocalPlayer->SetAttachedEffect(EFFECT_HOSTILE);
        else
            g_pLocalPlayer->ClearAttachedEffect();
    }
    else if ( byCape <= CNIFFreeBattlePvpSlot::CAPE_COUNT )
    {
        // Cape 1 .. 5: its box checked, its effect shown on request.
        if ( GetFrPvpWnd() && GetFrPvpWnd()->GetCapeButtons() )
        {
            pCapes = GetFrPvpWnd()->GetCapeButtons();
            switch ( byCape )
            {
            case 1: pCapes->SetRedCapeChecked(1);    break;
            case 2: pCapes->SetGrayCapeChecked(1);   break;
            case 3: pCapes->SetBlueCapeChecked(1);   break;
            case 4: pCapes->SetWhiteCapeChecked(1);  break;
            case 5: pCapes->SetYellowCapeChecked(1); break;
            }
        }
        if ( bShowEffect )
            g_pLocalPlayer->SetAttachedEffect(EFFECT_PVP_CAPE_RED + byCape - 1);
    }
    g_pLocalPlayer->SetUnknown828(0);
    m_dw70C = 0;   // inline 0x7796C0
}

// 0x77B140 (slot 12): the per-frame interface update.
void CGInterface::UpdateChildrenAndOrder()
{
    if ( !IsInFocusChain(1) )
    {
        g_bCaptureMode = 0;
        g_bShowItemNames = 0;
    }
    if ( !g_pLocalPlayer )
        return;

    SGFXCamera& camera = g_pMainFrame->m_Camera;
    if ( m_pCameraSlid->m_bTurning )
    {
        m_pCameraSlid->UpdateTurn();
        if ( camera.fPitch > CAMERA_PITCH_FADE )
            g_pLocalPlayer->SetFadeMode(0);
        UpdateFollowCamera();
        UpdateCameraCollision(0);
    }
    UpdateCameraMotion();
    m_pSkillCoolTime->UpdateCooldowns();
    m_pItemReuseDelay->Update();
    m_navDeadreckon.Update();

    const int nMouseX = g_pControler->m_nMouseX;
    const int nMouseY = g_pControler->m_nMouseY;
    if ( !CIGIDObject::GetGidObject(m_dwSelectedObjectId) )
        m_dwSelectedObjectId = 0;
    if ( !CIGIDObject::GetGidObject(m_dwTalkNpcId) )
        m_dwTalkNpcId = 0;
    DispatchOptionalClientCallback(&camera.vLookAt, &camera.vDirection, &camera.vUp);
    if ( m_nCameraMode == 1 || m_by424 )
        UpdateFollowCamera();

    // The right-drag camera option: while dragging the cursor stays where the drag started and its
    // movement turns the camera; a drag of more than 5 pixels is no click any more.
    if ( g_Game.m_gameOptions.byOption1C )
    {
        if ( m_bDragMoved )
        {
            POINT pt;
            pt.x = m_ptDragStart.x;
            pt.y = m_ptDragStart.y;
            ScreenToClient(g_pMainFrame->GetHWnd(), &pt);
            if ( m_nCameraMode != 2 )
            {
                camera.fPitch = (float)(camera.fPitch - (double)(pt.y - nMouseY) * MOUSE_TURN_SPEED);
                if ( camera.fPitch > CAMERA_PITCH_LIMIT )
                    camera.fPitch = CAMERA_PITCH_LIMIT;
            }
            if ( camera.fPitch < -CAMERA_PITCH_LIMIT )
                camera.fPitch = -CAMERA_PITCH_LIMIT;
            camera.fYaw = (float)(camera.fYaw - MOUSE_TURN_SPEED * (double)(pt.x - nMouseX));
            g_pControler->ShowCursor(false);
            SetCursorPos(m_ptDragStart.x, m_ptDragStart.y);
            if ( abs(pt.x - nMouseX) > DRAG_CANCEL_PIXELS || abs(pt.y - nMouseY) > DRAG_CANCEL_PIXELS )
                m_bDragging = 0;
        }
        else
        {
            g_pControler->ShowCursor(true);
        }
    }

    // The system message window shows its controls while the cursor is over it (option 7: else always).
    CIFSystemMessage* pSystemMessage = static_cast<CIFSystemMessage*>(m_windows.FindValueByKey(CONTROL_SYSTEM_MESSAGE, true));
    if ( g_Game.m_gameOptions.abOption00[7] && !pSystemMessage->HitTest(nMouseX, nMouseY) )
    {
        if ( pSystemMessage->AreControlsVisible() )
            pSystemMessage->SetControlsVisible(0);
    }
    else if ( !pSystemMessage->AreControlsVisible() )
    {
        pSystemMessage->SetControlsVisible(1);
    }

    // The chat viewer shows its controls while the cursor is over it or it is pinned.
    CIFChatViewer* pChatViewer = static_cast<CIFChatViewer*>(m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true));
    if ( pChatViewer->ContainsScreenPoint(nMouseX, nMouseY) )
    {
        if ( !pChatViewer->IsPinned() )
            pChatViewer->ShowChatViewerControls(1);
    }
    else
    {
        pChatViewer->ShowChatViewerControls(pChatViewer->IsPinned() != 0);
    }

    // The hovered slot rebuilds its tooltip once after an equipment change.
    if ( CIFSlotWithHelp::s_bRefreshHoverTooltip )
    {
        CGWnd* pHover = CGWnd::s_pHoverWindow;
        if ( pHover->IsKindOf(&g_CIFSlotWithHelpRuntimeClass) )
            static_cast<CIFWnd*>(pHover)->ShowTooltip();
        CIFSlotWithHelp::s_bRefreshHoverTooltip = FALSE;
    }
}

// 0x77C9F0: the Tab target: the next player beyond the selection's distance, else the nearest one
// (alive, attackable, shown; CanCycleToTarget); 0 for none.
DWORD CGInterface::FindNextTarget()
{
    float fSelectedDistance = -1.0f;
    float fNextDistance = FAR_DISTANCE;
    float fNearestDistance = FAR_DISTANCE;
    DWORD dwNearestId = 0;
    CICharactor* pNext = NULL;

    CIGIDObject* pSelected = CIGIDObject::GetGidObject(m_dwSelectedObjectId);
    if ( pSelected && pSelected->IsKindOf(&g_CICUserRuntimeClass) )
    {
        dwNearestId = m_dwSelectedObjectId;
        fSelectedDistance = pSelected->m_fDistanceToPlayer;
    }
    for ( CClassLink<CICharactor>* pLink = CClassLink<CICharactor>::IterFirst(); pLink;
          pLink = CClassLink<CICharactor>::IterNext() )
    {
        CICharactor* pCharactor = reinterpret_cast<CICharactor*>(
            reinterpret_cast<BYTE*>(pLink) - FIELD_OFFSET(CICharactor, m_charLink));
        if ( !pCharactor->IsKindOf(&g_CICUserRuntimeClass) )
            continue;
        const BYTE byVisibility = pCharactor->m_byVisibilityMode;
        if ( byVisibility == VISIBILITY_HIDDEN || byVisibility == VISIBILITY_7 || byVisibility == VISIBILITY_6
             || !CanCycleToTarget(pCharactor) || !(fNextDistance > pCharactor->m_fDistanceToPlayer) )
            continue;
        if ( fNearestDistance > pCharactor->m_fDistanceToPlayer )
        {
            dwNearestId = pCharactor->m_dwGID;
            fNearestDistance = pCharactor->m_fDistanceToPlayer;
        }
        if ( fSelectedDistance < pCharactor->m_fDistanceToPlayer )
        {
            pNext = pCharactor;
            fNextDistance = pCharactor->m_fDistanceToPlayer;
        }
    }
    return pNext ? pNext->m_dwGID : dwNearestId;
}

// 0x77D8D0 (message map: WM_KEYUP)
int CGInterface::OnKeyUp(int nChar, int nRepCnt, DWORD dwFlags)
{
    if ( m_bInputLock == 1 )
        return 1;
    if ( m_nTargetingMode )
        return IsTargetingModeActive();   // inline 0x779190

    // The debug camera keys.
    if ( m_bCameraFlag3CE )
    {
        switch ( nChar )
        {
        case VK_NUMPAD1: g_fDebugCameraStep = 0.1f; break;
        case VK_NUMPAD2: g_fDebugCameraStep = 0.2f; break;
        case VK_NUMPAD3: g_fDebugCameraStep = 0.5f; break;
        case VK_NUMPAD4: g_fDebugCameraStep = 1.0f; break;
        case VK_F8:
            // Store the current camera as a key of the camera data window.
            Beep(1000, 100);
            if ( m_pCameraDataWnd )
            {
                SGFXCamera& camera = g_pMainFrame->m_Camera;
                WORD wRegionId;
                m_pCameraDataWnd->SetCameraData(g_World.GetCurrentRegion(&wRegionId), &camera.vLookAt, &camera.fPitch);
                m_pCameraDataWnd->SetVisible(1);
            }
            break;
        }
    }

    switch ( TranslateHotkeyToCommand(&nChar, &dwFlags) )
    {
    case VK_LEFT:
        if ( !m_bCameraFlag3CE )
        {
            m_adwArrowKey[1] = 0;
            m_navDeadreckon.ClearMovementFlags(MOVE_FLAG_TURN_LEFT);
        }
        break;
    case VK_UP:
        if ( !IsUiBlockingInput(0) && !m_bCameraFlag3CE )
        {
            m_adwArrowKey[0] = 0;
            m_navDeadreckon.ClearMovementFlags(MOVE_FLAG_FORWARD);
            m_navDeadreckon.ClearTurnSendState();
            KillTimer(TIMER_ARROW_FORWARD);
        }
        break;
    case VK_RIGHT:
        if ( !m_bCameraFlag3CE )
        {
            m_adwArrowKey[2] = 0;
            m_navDeadreckon.ClearMovementFlags(MOVE_FLAG_TURN_RIGHT);
        }
        break;
    case VK_DOWN:
        if ( !m_bCameraFlag3CE )
            m_navDeadreckon.ClearMovementFlags(MOVE_FLAG_BACKWARD);
        break;
    case COMMAND_CAPTURE_MODE:
        g_bCaptureMode = 0;
        break;
    case COMMAND_ITEM_NAMES:
        g_bShowItemNames = 0;
        break;
    }
    return 1;
}


// 0x00EEF5F6 / 0x00EEF5F7: the siege allies / enemies (guild relation 201 / 203 / 202 / 204) are not
// drawn (CICUser / CICCos / CICGuard); hotkey commands 0x801F / 0x8020 flip them.
BYTE g_bHideSiegeAllies = 0;
BYTE g_bHideSiegeEnemies = 0;

namespace
{
    const int   MSGBOX_GAME_EXIT           = 30;    // F10: the exit box
    const int   WND_PARTY_MATCH_130        = 130;
    const int   WND_AUTO_POTION_135        = 135;
    const WORD  kOpSelectedUser30C4        = 0x30C4;   // {DWORD GID of the selected player}
    const int   QUICK_SLOT_PAGE_SPACE      = 40;    // Space held: the digits use the second bar
    const int   QUICK_SLOT_DIGIT_ZERO      = 10;    // '0' is the tenth slot
    const DWORD HEADING_MOVE_PERIOD        = 500;   // TIMER_HEADING_MOVE while the forward key steers

    // Hotkey commands (TranslateHotkeyToCommand) besides the window letters.
    const int   COMMAND_NONE               = -1;    // no binding: the digits use the quick bar
    const int   COMMAND_HWAN               = 9;
    const int   COMMAND_COS_ACTION         = 33;
    const int   COMMAND_COS_COMMAND_6      = 34;
    const int   COMMAND_COS_COMMAND_2      = 35;
    const int   COMMAND_COS_COMMAND_1      = 36;
    const int   COMMAND_COS_COMMAND_0      = 45;
    const int   COMMAND_COS_COMMAND_3      = 46;
    const int   COMMAND_WHISPER_REPLY      = 'R';
    const int   COMMAND_NEXT_COS           = 'W';
    const int   COMMAND_FIRST_SHORTCUT     = 'X';
    const int   COMMAND_NEXT_TARGET        = 0x8019;
    const int   COMMAND_PREVIOUS_TARGET    = 0x801A;
    const int   COMMAND_SELECTED_USER      = 0x801B;
    const int   COMMAND_TURN_TO_TARGET     = 0x801C;
    const int   COMMAND_HIDE_SIEGE_ALLIES  = 0x801F;
    const int   COMMAND_HIDE_SIEGE_ENEMIES = 0x8020;
    const BYTE  COS_ARG_NONE               = 0xFF;
}

// 0x799120: toggle the guild window (NIF 176), opened in the guild view.
void CGInterface::ToggleGuildWindow()
{
    static_cast<CNIFGuildWnd*>(g_NInterfaceResource.GetInterface(NIF_COMMUNITY))->ToggleGuildWindow();
}

// 0x780610 (message map: WM_KEYDOWN)
int CGInterface::OnKeyDown(int nChar, int nRepCnt, DWORD dwFlags)
{
    if ( m_bInputLock == 1 )
        return 1;
    if ( m_nTargetingMode )
        return IsTargetingModeActive();   // 0x779180 (the key arguments unused)

    // The fixed keys: the arrows move, F1 .. F4 page the quick bar, F9 the camera, F10 exits, F12 hides.
    switch ( nChar )
    {
    case VK_LEFT:
        if ( !IsUiBlockingInput(0) && !m_bCameraFlag3CE )
        {
            RequestStopMovement();
            m_adwArrowKey[1] = m_navDeadreckon.SetMovementFlags(MOVE_FLAG_TURN_LEFT);
        }
        break;
    case VK_UP:
        if ( !IsUiBlockingInput(0) && !m_bCameraFlag3CE )
        {
            RequestStopMovement();
            m_adwArrowKey[0] = m_navDeadreckon.SetMovementFlags(MOVE_FLAG_FORWARD);
            if ( m_adwArrowKey[0] && m_navDeadreckon.ComputeApproachDirection() )
                AddTimer(TIMER_ARROW_FORWARD, HEADING_MOVE_PERIOD);   // 0x777B90
        }
        break;
    case VK_RIGHT:
        if ( !IsUiBlockingInput(0) && !m_bCameraFlag3CE )
        {
            RequestStopMovement();
            m_adwArrowKey[2] = m_navDeadreckon.SetMovementFlags(MOVE_FLAG_TURN_RIGHT);
        }
        break;
    case VK_F1:
    case VK_F2:
    case VK_F3:
    case VK_F4:
        GetUnderMenuBar()->SetShortcutPage(nChar - VK_F1);
        break;
    case VK_F9:
        CycleCameraMode(-1);
        break;
    case VK_F10:
        if ( !GetNewItemMallWnd() )
        {
            CMessageBoxManager* pBoxes = GetMessageBoxManager();
            if ( !pBoxes->HasMessageBox(MSGBOX_GAME_EXIT) )
                pBoxes->CreateMessageBox(g_pCGInterface, MSGBOX_GAME_EXIT, 0, g_dwLocalPlayerGID, LWString(L""));
        }
        break;
    case VK_F12:
        ToggleAllWindows();
        break;
    default:
        break;
    }

    // The bound hotkeys.
    const int nCommand = TranslateHotkeyToCommand(&nChar, &dwFlags);
    switch ( nCommand )
    {
    case COMMAND_HWAN:
        ReleaseHwanIfFull();
        break;
    case COMMAND_COS_ACTION:
        static_cast<CIFCOSManager*>(GetCosManagerWnd())->ToggleActiveCOSAction();
        break;
    case COMMAND_COS_COMMAND_6:
        static_cast<CIFCOSManager*>(GetCosManagerWnd())->RelayToActiveCOSControl(6, COS_ARG_NONE);
        break;
    case COMMAND_COS_COMMAND_2:
        static_cast<CIFCOSManager*>(GetCosManagerWnd())->RelayToActiveCOSControl(2, COS_ARG_NONE);
        break;
    case COMMAND_COS_COMMAND_1:
        static_cast<CIFCOSManager*>(GetCosManagerWnd())->RelayToActiveCOSControl(1, COS_ARG_NONE);
        break;
    case COMMAND_COS_COMMAND_0:
        static_cast<CIFCOSManager*>(GetCosManagerWnd())->RelayToActiveCOSControl(0, COS_ARG_NONE);
        break;
    case COMMAND_COS_COMMAND_3:
        static_cast<CIFCOSManager*>(GetCosManagerWnd())->RelayToActiveCOSControl(3, COS_ARG_NONE);
        break;
    case 'A':
        ToggleWindow74();
        break;
    case 'C':
        ToggleQuestPanel();
        break;
    case 'E':
        TogglePartyMatchWnd(m_windows.FindValueByKey(WND_PARTY_MATCH_130, true) ? 0 : 1);
        break;
    case 'G':
        OnHotkeyCommand(100, 1008);
        break;
    case 'H':
        ToggleHelpWindow();
        break;
    case 'I':
        ToggleInventoryPanel();
        break;
    case 'L':
        ToggleWindow77();
        break;
    case 'M':
        ToggleWorldMapGuide();
        break;
    case 'N':
        OnHotkeyCommand(100, 1000);
        break;
    case 'P':
        ToggleWindow72();
        break;
    case 'Q':
        ToggleQuestListWindow();
        break;
    case COMMAND_WHISPER_REPLY:
    {
        // whisper back to the last whisper's sender
        CIFChatViewer* pChat = static_cast<CIFChatViewer*>(m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true));
        LWString strTarget = pChat->GetLastWhisperTarget();
        if ( !strTarget.empty() )
            static_cast<CIFChatViewer*>(m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true))
                ->SetWhisperPrefix(&strTarget);   // inline 0x777D10
        break;
    }
    case 'S':
        ToggleSkillPanel();
        break;
    case 'T':
        ToggleAutoPotionWnd(m_windows.FindValueByKey(WND_AUTO_POTION_135, true) ? 0 : 1);
        break;
    case 'U':
        ToggleGuildWindow();
        break;
    case COMMAND_CAPTURE_MODE:
        g_bCaptureMode = 1;
        break;
    case COMMAND_NEXT_COS:
        static_cast<CIFCOSManager*>(GetCosManagerWnd())->SelectNextCOS();
        break;
    case COMMAND_FIRST_SHORTCUT:
        GetUnderMenuBar()->ActivateShortcut(0);
        break;
    case 'Y':
        ToggleEnchantWnd(g_NInterfaceResource.GetInterface(NIF_ENCHANT) ? 0 : 1);
        break;
    case COMMAND_ITEM_NAMES:
        g_bShowItemNames = 1;
        break;
    case COMMAND_NEXT_TARGET:
        if ( const DWORD dwNext = FindNextTarget() )
            SendSelectTargetPacket(dwNext);
        break;
    case COMMAND_PREVIOUS_TARGET:
        if ( CIGIDObject::GetGidObject(m_dwPrevSelectedObjectId) )
            SendSelectTargetPacket(m_dwPrevSelectedObjectId);
        else
            m_dwPrevSelectedObjectId = 0;
        break;
    case COMMAND_SELECTED_USER:
    {
        CIGIDObject* pSelected = CIGIDObject::GetGidObject(m_dwSelectedObjectId);
        if ( pSelected && pSelected->IsKindOf(&g_CICUserRuntimeClass) && BeginNetRequest(kOpSelectedUser30C4, FALSE) )
        {
            CMsgStreamBuffer msg(kOpSelectedUser30C4);
            msg.BeginWrite();
            msg << m_dwSelectedObjectId;
            msg.BeginRead();
            SendNetMessage(&msg);
        }
        break;
    }
    case COMMAND_TURN_TO_TARGET:
        TurnCameraToTarget(m_dwSelectedObjectId);
        break;
    case COMMAND_HIDE_SIEGE_ALLIES:
        g_bHideSiegeAllies = !g_bHideSiegeAllies;
        break;
    case COMMAND_HIDE_SIEGE_ENEMIES:
        g_bHideSiegeEnemies = !g_bHideSiegeEnemies;
        break;
    case COMMAND_NONE:
    {
        // No binding: Ctrl + 1..8 selects a party member, the digits use the quick bar (Space: the
        // second bar).
        const int nBase = GetKeyState(VK_SPACE) < 0 ? QUICK_SLOT_PAGE_SPACE : 0;
        if ( GetKeyState(VK_CONTROL) < 0 )
        {
            if ( nChar >= '1' && nChar <= '8' )
                SelectPartyMemberByHotkey(nChar);
        }
        else if ( nChar >= '1' && nChar <= '9' )
        {
            GetUnderMenuBar()->ActivateShortcut(nBase + (nChar - '0'));
        }
        else if ( nChar == '0' )
        {
            GetUnderMenuBar()->ActivateShortcut(nBase + QUICK_SLOT_DIGIT_ZERO);
        }
        break;
    }
    default:
        break;
    }
    return 1;
}

namespace
{
    // "simple_msgbox_type" of the boxes HandleMessageBoxResult answers.
    const int   SIMPLE_MSGBOX_DROP_ITEM     = 1;    // invenitem_*: drop the inventory item
    const int   SIMPLE_MSGBOX_REQUEST_2     = 2;    // answer a request (0x3080 {1, answer})
    const int   SIMPLE_MSGBOX_OPEN_STALL    = 3;
    const int   SIMPLE_MSGBOX_REQUEST_4     = 4;    // as 2
    const int   SIMPLE_MSGBOX_CLOSE_NPC     = 6;
    const int   SIMPLE_MSGBOX_SELL_ITEM     = 7;    // is_quick_sell: the store's pending sale
    const int   SIMPLE_MSGBOX_REQUEST_8     = 8;    // yes: {1, 1}; no: {2, WORD 0}
    const int   SIMPLE_MSGBOX_REQUEST_7483  = 9;
    const int   SIMPLE_MSGBOX_PREMIUM       = 10;   // category_premium_item / active_state / id
    const int   SIMPLE_MSGBOX_USE_SLOT      = 11;   // SLOT: use the inventory item
    const int   ANSWER_YES                  = 1;
    const BYTE  REQUEST_ANSWER              = 1;    // 0x3080 kinds
    const BYTE  REQUEST_REFUSE              = 2;
    const WORD  kOpRequest7483              = 0x7483;
    const WORD  kOpPremiumState             = 0x34BF;   // {BYTE category, BYTE active}
    const int   SLOT_AREA_INVENTORY         = 70;
    const int   SLOT_AREA_STORE             = 15;
    const int   WND_STORE_15                = 15;   // CIFStoreForPackage
    const BYTE  OBJECT_KIND_NO_JOB          = 4;    // CICharactor::GetObjectKind: a stall may be opened
    const int   TEXT_STALL_JOB_SUIT         = 15419;
    const int   TEXT_STALL_ENCHANT_BUSY     = 21526;
    const int   SYSMSG_TYPE_10              = 10;

    // Request 0x3080 {byKind, byAnswer}.
    void SendRequestAnswer(BYTE byKind, BYTE byAnswer)
    {
        if ( !BeginNetRequest(kOpRequestAnswer, FALSE) )
            return;
        CMsgStreamBuffer msg(kOpRequestAnswer);
        msg.BeginWrite();
        msg << byKind << byAnswer;
        msg.BeginRead();
        SendNetMessage(&msg);
    }
}

// 0x788840 (message map: the answer of a simple message box). dwBox is the id of a simple message
// box (CreateSimpleMsgBox) or the box window itself; its "simple_msgbox_type" parameter decides.
int CGInterface::HandleMessageBoxResult(DWORD dwBox, int nAnswer)
{
    CIFMessageBox* pBox = static_cast<CIFMessageBox*>(GetSimpleMsgBox(dwBox));
    const bool bNotSimple = pBox == NULL;
    if ( bNotSimple )
        pBox = reinterpret_cast<CIFMessageBox*>(dwBox);

    switch ( pBox->GetParam("simple_msgbox_type") )
    {
    case SIMPLE_MSGBOX_DROP_ITEM:
        if ( nAnswer == ANSWER_YES )
        {
            const int nParentKind = pBox->GetParam("invenitem_ParentWndKind");
            const int nSlot = pBox->GetParam("invenitem_slotIndex");
            if ( nParentKind == SLOT_AREA_INVENTORY )
            {
                // only while the slot still holds the item the box asked about
                CSOItem* pItem = GetMainPopup()->GetInventory()->GetItemAt(nSlot);
                const DWORD dwRefId = pBox->GetParam("invenitem_refID");
                if ( pItem->GetRefItemId() == dwRefId )
                    SendItemMovePacket(SLOT_AREA_INVENTORY, nSlot, 0, 0, 1, 0);
            }
        }
        break;

    case SIMPLE_MSGBOX_REQUEST_2:
    case SIMPLE_MSGBOX_REQUEST_4:
        SendRequestAnswer(REQUEST_ANSWER, (BYTE)nAnswer);
        break;

    case SIMPLE_MSGBOX_OPEN_STALL:
    {
        if ( g_pLocalPlayer->GetObjectKind() != OBJECT_KIND_NO_JOB )
        {
            ShowSystemMessage(SYSMSG_TYPE_10, TEXT_STALL_JOB_SUIT, kSystemMessageColor, 0, 1);
            break;
        }
        if ( nAnswer == ANSWER_YES )
            static_cast<CIFMagicStateBoard*>(g_pCGInterface->m_windows.FindValueByKey(WND_MAGIC_STATE_22, true))
                ->RefreshItemStateData();
        g_pCGInterface->ToggleStallWnd(1);
        CIFStall* pStall = static_cast<CIFStall*>(m_windows.FindValueByKey(WND_STALL, true));
        CNIFWnd* pEnchant = g_NInterfaceResource.GetInterface(NIF_ENCHANT);
        if ( pEnchant && pEnchant->IsVisible() )
        {
            g_pCGInterface->ShowSystemMessage(SYSMSG_TYPE_STALL, TEXT_STALL_ENCHANT_BUSY, kSystemMessageColor, 0, 1);
            break;
        }
        if ( pStall->IsVisible() || pStall->GetInputKind() )
            break;
        pStall->ResetStall();
        pStall->SetOwner(g_dwLocalPlayerGID);
        break;
    }

    case SIMPLE_MSGBOX_CLOSE_NPC:
        if ( nAnswer == ANSWER_YES )
            g_pCGInterface->SendNpcCloseRequest();
        break;

    case SIMPLE_MSGBOX_SELL_ITEM:
    {
        if ( nAnswer != ANSWER_YES )
            break;
        CIFSlotWithHelp* pSlot = static_cast<CIFSlotWithHelp*>(
            static_cast<CIFStoreForPackage*>(g_pCGInterface->m_windows.FindValueByKey(WND_STORE_15, true))->m_pPendingSellSlot);
        const bool bQuickSell = pBox->GetParam("is_quick_sell") != 0;
        if ( !pSlot )
            break;
        if ( bQuickSell )
        {
            // an expendable sells its whole stack, anything else one piece
            CSOItem* pItem = pSlot->GetSlotObject();
            const int nQuantity = STypeID(pItem->GetRefObjData()->wTypeBits).IsExpendable() ? (int)pItem->GetOverlapCount() : 1;
            g_pCGInterface->SendItemMovePacket(SLOT_AREA_INVENTORY, pSlot->GetSourceIndex(), SLOT_AREA_STORE, -1, nQuantity, 0);
        }
        else
        {
            g_pCGInterface->GetMainPopup()->GetInventory()->OpenSellDialog(pSlot, pSlot->GetSlotKind());
        }
        break;
    }

    case SIMPLE_MSGBOX_REQUEST_8:
        if ( nAnswer == ANSWER_YES )
        {
            SendRequestAnswer(REQUEST_ANSWER, 1);
        }
        else if ( BeginNetRequest(kOpRequestAnswer, FALSE) )
        {
            const BYTE byKind = REQUEST_REFUSE;
            const WORD wTextId = 0;
            CMsgStreamBuffer msg(kOpRequestAnswer);
            msg.BeginWrite();
            msg << byKind << wTextId;
            msg.BeginRead();
            SendNetMessage(&msg);
        }
        break;

    case SIMPLE_MSGBOX_REQUEST_7483:
        if ( nAnswer == ANSWER_YES && BeginNetRequest(kOpRequest7483, FALSE) )
        {
            CMsgStreamBuffer msg(kOpRequest7483);
            msg.BeginWrite();
            msg.BeginRead();
            SendNetMessage(&msg);
        }
        break;

    case SIMPLE_MSGBOX_PREMIUM:
        if ( nAnswer == ANSWER_YES )
        {
            const BYTE byCategory = (BYTE)pBox->GetParam("category_premium_item");
            if ( BeginNetRequest(kOpPremiumState, FALSE) )
            {
                CMsgStreamBuffer msg(kOpPremiumState);
                msg.BeginWrite();
                const BYTE byActive = (BYTE)pBox->GetParam("active_state");
                msg << byCategory << byActive;
                msg.BeginRead();
                SendNetMessage(&msg);
            }
            static_cast<CIFMagicStateBoard*>(g_pCGInterface->m_windows.FindValueByKey(WND_MAGIC_STATE_22, true))
                ->SetPremiumStateFlag(byCategory, pBox->GetParam("id"), 1);
        }
        break;

    case SIMPLE_MSGBOX_USE_SLOT:
        if ( nAnswer )
            SendUseItemPacket(pBox->GetParam("SLOT"), -1, -1);
        if ( !g_bClickToDrag )
            g_bClickToDrag = 1;
        break;

    default:
        break;
    }

    if ( bNotSimple )
        CGWnd::ScheduleWindowDelete(pBox);
    else
        CloseSimpleMsgBox(dwBox);
    return 1;
}


namespace
{
    // The windows ArrangeWindows places (m_windows / NIF control ids).
    const int   ARRANGE_MINIMAP            = 10;
    const int   ARRANGE_WND_410            = 410;
    const int   ARRANGE_MAIN_POPUP         = 25;
    const DWORD ARRANGE_NIF_MINI_QUEST     = 173;
    const DWORD ARRANGE_NIF_EVENT_WORD     = 178;
    const DWORD ARRANGE_NIF_SERVER_EVENT   = 180;
    const int   ARRANGE_SYSTEM_MESSAGE     = 68;
    const int   ARRANGE_COS_MANAGER        = 39;
    const int   ARRANGE_ALARM_GUIDE        = 158;
    const int   ARRANGE_EXT_QUICK_SLOT     = 133;
    const int   ARRANGE_WND_28             = 28;    // lifted by 60 pixels
    const int   ARRANGE_SCREEN_WIDTH_800   = 800;
    const int   ARRANGE_EDGE_MARGIN        = 24;    // a window this close to the right / bottom edge is pulled in
    // The windows centred (and their positions saved) on a new layout.
    const int   s_anCenteredWindows[] = { 33, 15, 23, 19, 26, 98, 30, 32, 31, 28 };
    // The windows that keep their height but move to x = 80.
    const int   s_anLeftWindows[] = { 30, 19, 145, 15 };
    const int   ARRANGE_LEFT_X             = 80;
}

// 0x79F030 (OnCreate and the resolution changes): place the HUD windows for the current screen size,
// centre the dialog windows and pull every window that left the screen back in.
void CGInterface::ArrangeWindows()
{
    const int nScreenWidth = GetCurrentDisplayConfig()->nScreenWidth;
    const int nScreenHeight = GetCurrentDisplayConfig()->nScreenHeight;

    // The top right: the minimap, window 410 left of it, the main popup above the bottom right.
    static_cast<CIFWnd*>(m_windows.FindValueByKey(ARRANGE_MINIMAP, true))->MoveTo(nScreenWidth - 129, 0);
    SIZE size;
    m_windows.FindValueByKey(ARRANGE_WND_410, true)->GetSize(&size);
    static_cast<CIFWnd*>(m_windows.FindValueByKey(ARRANGE_WND_410, true))->MoveTo(nScreenWidth - size.cx - 129, 68);
    CIFWnd* pMainPopup = static_cast<CIFWnd*>(m_windows.FindValueByKey(ARRANGE_MAIN_POPUP, true));
    SIZE sizePopup;
    pMainPopup->GetSize(&sizePopup);
    pMainPopup->MoveTo(nScreenWidth - sizePopup.cx - 44, nScreenHeight - sizePopup.cy - 200);

    // The under menu bar at the bottom centre, the chat above it.
    if ( GetUnderMenuBar() )
    {
        GetUnderMenuBar()->MoveTo((nScreenWidth - 800) / 2, nScreenHeight - 68);
        SIZE sizeUnderBar;
        GetUnderMenuBar()->GetSize(&sizeUnderBar);
        SIZE sizeChat;
        m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true)->GetSize(&sizeChat);
        static_cast<CIFWnd*>(m_windows.FindValueByKey(CONTROL_CHAT_VIEWER, true))
            ->MoveTo(2, nScreenHeight - sizeUnderBar.cy - sizeChat.cy);
    }
    if ( g_NInterfaceResource.GetInterface(ARRANGE_NIF_MINI_QUEST) )
    {
        POINT pt;
        g_NInterfaceResource.GetInterface(ARRANGE_NIF_MINI_QUEST)->GetPosition(&pt);
        g_NInterfaceResource.GetInterface(ARRANGE_NIF_MINI_QUEST)->MoveTo(nScreenWidth - 324, pt.y);
    }
    if ( g_NInterfaceResource.GetInterface(ARRANGE_NIF_EVENT_WORD) )
        static_cast<CNIFEventWord*>(g_NInterfaceResource.GetInterface(ARRANGE_NIF_EVENT_WORD))->CenterHorizontally();
    static_cast<CIFSystemMessage*>(m_windows.FindValueByKey(ARRANGE_SYSTEM_MESSAGE, true))->Layout();
    static_cast<CIFCOSManager*>(m_windows.FindValueByKey(ARRANGE_COS_MANAGER, true))->ArrangeStatusWindows();
    static_cast<CIFCOSManager*>(m_windows.FindValueByKey(ARRANGE_COS_MANAGER, true))->RefreshCOSControls();
    static_cast<CIFWnd*>(m_windows.FindValueByKey(WND_EQUIP_STATE_IMG, true))->MoveTo(nScreenWidth - 200, 74);
    static_cast<CIFWnd*>(m_windows.FindValueByKey(ARRANGE_ALARM_GUIDE, true))->MoveTo(nScreenWidth - 6, 180);

    // The delay gauges above the chat (centred, fixed at 800 x 600).
    CIFWnd* pDelayGauge = static_cast<CIFWnd*>(m_windows.FindValueByKey(WND_DELAY_GAUGE, true));
    if ( nScreenWidth == ARRANGE_SCREEN_WIDTH_800 )
        pDelayGauge->MoveTo(405, nScreenHeight - 165);
    else
        pDelayGauge->MoveTo((nScreenWidth - 192) / 2, nScreenHeight - 165);
    static_cast<CIFDelayGaugeBoard*>(m_windows.FindValueByKey(WND_DELAY_GAUGE, true))->LayoutDelays();

    // The extension quick slot: its saved place, else the right edge.
    if ( CIFWnd* pExtQuickSlot = static_cast<CIFWnd*>(m_windows.FindValueByKey(ARRANGE_EXT_QUICK_SLOT, true)) )
    {
        POINT ptSaved;
        if ( GetSavedWndPosition(ARRANGE_EXT_QUICK_SLOT, &ptSaved, TRUE) )
        {
            pExtQuickSlot->MoveTo(ptSaved.x, ptSaved.y);
        }
        else
        {
            SIZE sizeSlot;
            pExtQuickSlot->GetSize(&sizeSlot);
            pExtQuickSlot->MoveTo(nScreenWidth - sizeSlot.cx - 26, 181);
        }
        POINT pt;
        pExtQuickSlot->GetPosition(&pt);
        SaveWndPosition(ARRANGE_EXT_QUICK_SLOT, pt.x, pt.y);
    }
    if ( g_NInterfaceResource.GetInterface(ARRANGE_NIF_SERVER_EVENT) )   // inlined 0x799490
        g_NInterfaceResource.GetInterface(ARRANGE_NIF_SERVER_EVENT)->MoveTo(nScreenWidth - 244, 65);

    // The dialog windows: centred, the storages and the NPC windows at the left.
    for ( size_t i = 0; i < sizeof(s_anCenteredWindows) / sizeof(s_anCenteredWindows[0]); ++i )
        CenterWndAndSavePosition(s_anCenteredWindows[i], NULL);
    for ( size_t i = 0; i < sizeof(s_anLeftWindows) / sizeof(s_anLeftWindows[0]); ++i )
    {
        if ( m_windows.FindValueByKey(s_anLeftWindows[i], true) )
        {
            POINT pt;
            m_windows.FindValueByKey(s_anLeftWindows[i], true)->GetPosition(&pt);
            static_cast<CIFWnd*>(m_windows.FindValueByKey(s_anLeftWindows[i], true))->MoveTo(ARRANGE_LEFT_X, pt.y);
        }
    }
    static_cast<CIFWnd*>(m_windows.FindValueByKey(WND_MAGIC_STATE_22, true))->MoveTo(218, 10);
    m_windows.FindValueByKey(ARRANGE_WND_28, true)->TranslateSubtree(0, -60);   // via the stdcall forwarder 0xB90DB0
    PositionFrPvpWnd();

    // Every child window that left the screen (its left / top edge within 24 pixels of the right /
    // bottom edge) is pulled back in.
    LVector<int>::Type vecIds;
    CollectChildControlIds(&vecIds);
    for ( LVector<int>::Type::iterator it = vecIds.begin(); it != vecIds.end(); ++it )
    {
        CIFWnd* pWnd = static_cast<CIFWnd*>(m_windows.FindValueByKey(*it, true));
        if ( !pWnd )
            continue;
        RECT rc;
        pWnd->GetRect(&rc);   // {x, y, cx, cy}
        bool bMove = false;
        if ( nScreenWidth - ARRANGE_EDGE_MARGIN <= rc.left )
        {
            rc.left = nScreenWidth - rc.right;
            bMove = true;
        }
        if ( nScreenHeight - ARRANGE_EDGE_MARGIN <= rc.top )
        {
            rc.top = nScreenHeight - rc.bottom;
            bMove = true;
        }
        if ( bMove )
            pWnd->MoveTo(rc.left, rc.top);
    }
}

// 0x782620 (index CreateMessageBox): replace window 31 by a new practice box (kinds 0 / 3: the skill
// practice box, 320 x 334; 1 / 4: the skill removal box, 300 x 244), raise it and centre it.
CIFWnd* CGInterface::CreatePracticeBox(int nKind)
{
    RECT rc = { 0, 0, 0, 0 };
    SGWndRuntimeClass* pClass = NULL;
    switch ( nKind )
    {
    case PRACTICE_BOX_SKILL:
    case PRACTICE_BOX_SKILL_3:
        rc.right = 320;
        rc.bottom = 334;
        pClass = &g_CIFSkillPracticeBoxRuntimeClass;
        break;
    case PRACTICE_BOX_REMOVAL:
    case PRACTICE_BOX_REMOVAL_4:
        rc.right = 300;
        rc.bottom = 244;
        pClass = &g_CIFSkillRemovalBoxRuntimeClass;
        break;
    }
    if ( pClass )
    {
        m_pMessageBox = static_cast<CIFWnd*>(CGWnd::CreateWnd(this, pClass, &rc, CONTROL_MESSAGE_BOX, 0));
        CTextBoard* pBoard = m_pMessageBox;
        pBoard->SetPrimaryTextureName(LString("interface\\messagebox\\msgbox2_window_"), 0, 0);   // slot 13
        m_pMessageBox = m_windows.ReplaceInterface(CONTROL_MESSAGE_BOX, m_pMessageBox);
    }
    m_pMessageBox->RequestTailReorder();
    CenterWndAndSavePosition(CONTROL_MESSAGE_BOX, NULL);
    return m_pMessageBox;
}

// 0x7836D0: the abnormal states of the local player become dwMask (pSlots: the state of each bit):
// the magic state board shows / drops each bit, and a state that came or went is announced.
void CGInterface::ApplyOptionMask(DWORD dwMask, int /*nUnused*/, const LVector<SAbnormalState>::Type* pSlots)
{
    CIFMagicStateBoard* pBoard = static_cast<CIFMagicStateBoard*>(m_windows.FindValueByKey(WND_MAGIC_STATE_22, true));
    LWString strKey;
    DWORD dwBit = 1;
    for ( int i = 0; i < ABNORMAL_STATE_COUNT; ++i, dwBit <<= 1 )
    {
        strKey.assign(L"", (size_t)0);
        if ( dwMask & dwBit )
        {
            const SAbnormalState state = (*pSlots)[i];
            pBoard->UpdateAbnormalState(dwBit, 1, &state);
            if ( !(dwBit & m_dwShownAbnormalMask) )
            {
                strKey.assign(L"UIIT_MSG_STATE_SKILL_CURSING_");
                strKey.append(MultiToLWString(GetAbnormalStateInfo(dwBit, 1)));
            }
        }
        else
        {
            pBoard->UpdateAbnormalState(dwBit, 0, NULL);
            if ( dwBit & m_dwShownAbnormalMask )
            {
                strKey.assign(L"UIIT_MSG_STATE_SKILL_CURSING_RELEASE_");
                strKey.append(MultiToLWString(GetAbnormalStateInfo(dwBit, 1)));
            }
        }
        if ( !strKey.empty() )
        {
            const LWString strText(*g_TextStringManager.GetText(strKey));
            ShowSystemMessageByType(SYSMSG_TYPE_STATE, strText.c_str());
            ShowNotificationIfNonEmpty(&strText);
        }
    }
    m_dwShownAbnormalMask = dwMask;
    pBoard->LayoutStateIcons();
}

// 0x78ABE0 (slot 28): an item dragged out of a slot and dropped on the bare interface: an inventory
// item asks whether to drop it to the ground (the simple box keeps the slot), an equipment item is
// refused with a message.
char CGInterface::DefaultReject(CGWnd* pSource, int /*arg2*/, int nDepth)
{
    if ( nDepth )
        return 0;
    CIFSlotWithHelp* pSlot = static_cast<CIFSlotWithHelp*>(pSource);
    const int nSlot = pSlot->GetSlotKind() == SLOT_KIND_EQUIPMENT
                          ? g_pLocalPlayer->m_abyEquipSlotIndex[pSlot->GetSourceIndex()]
                          : pSlot->GetSourceIndex();
    if ( pSlot->GetSlotKind() == SLOT_KIND_INVENTORY )
    {
        CSOItem* pItem = GetMainPopup()->GetInventory()->GetItemAt((BYTE)nSlot);
        CIFMessageBox* pBox = CreateSimpleMsgBox(this, LWString(g_TextStringManager.GetText(L"UIIT_MSG_DROP_WARNING_1")->c_str()),
                                                 LWString(L"UIIT_STT_CONFIRM_BOX"), 1, NULL);
        pBox->SetMessageText(LWString(g_TextStringManager.GetText(L"UIIT_MSG_DROP_WARNING_2")->c_str()), 0xFFFFFFFF, 1);
        ShowSystemMessageByType(SYSMSG_TYPE_WARNING, g_TextStringManager.GetText(L"UIIT_MSG_DROP_WARNING_1")->c_str());
        ShowSystemMessageByType(SYSMSG_TYPE_WARNING, g_TextStringManager.GetText(L"UIIT_MSG_DROP_WARNING_2")->c_str());
        pBox->SetParam("simple_msgbox_type", 1);
        pBox->SetParam("invenitem_ParentWndKind", pSlot->GetSlotKind());
        pBox->SetParam("invenitem_refID", pItem->GetRefItemId());
        pBox->SetParam("invenitem_slotIndex", nSlot);
        pBox->AddToTopLevelList();
    }
    else if ( pSlot->GetSlotKind() == SLOT_KIND_EQUIPMENT )
    {
        ShowSystemMessage(1, TEXT_EQUIPMENT_NO_DROP, COLOR_DEFAULT, 0, 1);
    }
    return 1;
}

// 0x78E0E0: the camera paths of the debug modes: m_bCameraFlag3CD plays the camera data window's
// scenario; m_bCameraFlag3CE flies the camera with the keys (W / S forward, A / D sideways, the arrows
// turn and tilt, Q / E roll) unless the camera data window or the console shows.
void CGInterface::UpdateCameraMotion()
{
    if ( m_bCameraFlag3CE )
    {
        m_pSelectionDecal->m_bShown = FALSE;
        m_pSelectionDecal->m_dwTrackedGID = 0;
    }
    SGFXCamera& camera = g_pMainFrame->m_Camera;
    if ( m_bCameraFlag3CD )
    {
        WORD wRegionId;
        m_pCameraDataWnd->GetCameraObject()->GetScenario()->Evaluate(g_fElapsedTime, &wRegionId, &camera.vLookAt,
                                                                     &camera.fPitch);
        return;
    }
    if ( !m_bCameraFlag3CE || m_pCameraDataWnd->IsVisible() == 1 || g_Game.m_pConsole->IsVisible() == 1 )
        return;

    const float fSpeed = m_f7D0;
    // Forward / backward along the view direction.
    D3DXVECTOR3 vForward = camera.vLookAt - camera.vEye;
    D3DXVec3Normalize(&vForward, &vForward);   // Vector3::Normalize 0x410CD0
    m_afCameraMotion[0] = UpdateAxisVelocity(g_pControler->IsKeyDown('W'), g_pControler->IsKeyDown('S'),
                                             m_afCameraMotion[0]);
    camera.vLookAt += vForward * m_afCameraMotion[0] * fSpeed * g_fElapsedTime;
    // Turn.
    m_afCameraMotion[2] = UpdateAxisVelocity(g_pControler->IsKeyDown(VK_LEFT), g_pControler->IsKeyDown(VK_RIGHT),
                                             m_afCameraMotion[2]);
    camera.fYaw -= m_afCameraMotion[2] * g_fElapsedTime + m_afCameraMotion[2] * g_fElapsedTime;
    // Sideways along the turned x axis.
    m_afCameraMotion[1] = UpdateAxisVelocity(g_pControler->IsKeyDown('D'), g_pControler->IsKeyDown('A'),
                                             m_afCameraMotion[1]);
    const D3DXVECTOR3 vSide = RotateVectorAroundYAxis(camera.fYaw, D3DXVECTOR3(1.0f, 0.0f, 0.0f));
    camera.vLookAt += vSide * m_afCameraMotion[1] * fSpeed * g_fElapsedTime;
    // Tilt.
    m_afCameraMotion[3] = UpdateAxisVelocity(g_pControler->IsKeyDown(VK_UP), g_pControler->IsKeyDown(VK_DOWN),
                                             m_afCameraMotion[3]);
    camera.fPitch += m_afCameraMotion[3] * g_fElapsedTime + m_afCameraMotion[3] * g_fElapsedTime;
    // Roll.
    m_afCameraMotion[4] = UpdateAxisVelocity(g_pControler->IsKeyDown('Q'), g_pControler->IsKeyDown('E'),
                                             m_afCameraMotion[4]);
    camera.fRoll += m_afCameraMotion[4] * g_fElapsedTime + m_afCameraMotion[4] * g_fElapsedTime;
}

// --- the window modes and the game guide (unit C_CGInterface_3) ---


namespace
{
    const int   WND_TRADE_INFO             = 159;
    const int   GUIDE_ICON_EVENT           = 41;    // the alarm guide icon of the event guide
}

// 0x77A220 (index ClassifyElapsedTime; thiscall on the threshold pair): 0 up to pbyHours[0] hours of
// wSeconds, 1 up to pbyHours[1] hours, 2 beyond.
int CGInterface::ClassifyFatigueTime(const BYTE* pbyHours, WORD wSeconds)
{
    if ( wSeconds <= 3600 * pbyHours[0] )
        return 0;
    return (wSeconds > 3600 * pbyHours[1]) + 1;
}

// 0x79DFF0: bHide hides every visible child window of the interface (remembering all but the target
// window in s_vecHiddenWindows); off shows the remembered ones again.
void CGInterface::SetHideAllWndsMode(BYTE bHide)
{
    if ( !bHide )
    {
        m_bHideStatusBars = 0;
        for ( LVector<DWORD>::Type::iterator it = s_vecHiddenWindows.begin(); it != s_vecHiddenWindows.end(); ++it )
        {
            if ( CGWnd* pWnd = CGWnd::GetWindowById(*it) )
                pWnd->SetVisible(1);
        }
        s_vecHiddenWindows.clear();
        return;
    }
    m_bHideStatusBars = 1;
    s_vecHiddenWindows.clear();
    LVector<DWORD>::Type vecIds;
    CollectChildWindowIds(&vecIds);
    for ( LVector<DWORD>::Type::iterator it = vecIds.begin(); it != vecIds.end(); ++it )
    {
        CGWnd* pWnd = CGWnd::GetWindowById(*it);
        if ( !pWnd->IsVisible() )
            continue;
        pWnd->SetVisible(0);
        if ( !pWnd->IsKindOf(&g_CIFTargetWindowRuntimeClass) )
            s_vecHiddenWindows.push_back(*it);
    }
}

// 0x79E1A0: flip the hide-all-windows mode (the body of SetHideAllWndsMode, inlined).
void CGInterface::ToggleAllWindows()
{
    SetHideAllWndsMode(m_bHideStatusBars == 0);
}

// 0x79E350: close the window an escape closes: the target window's click mode, the storage or the NPC
// store opened from the NPC talk, the NPC window, or the skill withdrawal window (with its removal box);
// then the interface state set and the inventory-store mode end.
void CGInterface::OnEscapeCloseWnds()
{
    CIFWnd* pTarget = m_windows.FindValueByKey(WND_TARGET, true);
    if ( static_cast<CIFTargetWindow*>(pTarget)->m_dwRefObjId )   // inline 0x778120: a target is shown
        pTarget->CloseWindow();

    if ( m_by7B6 || m_by7B5 )
    {
        // The storage (19) or the NPC store (15) of the talk.
        const int nId = m_by7B6 ? WND_STORAGE : WND_NPC_STORE;
        m_windows.FindValueByKey(nId, true)->SetVisible(0);
        if ( m_by7B6 )
            m_by7B6 = 0;   // inline 0x799310
        else
            m_by7B5 = 0;   // inline 0x7992F0
        ForgetHiddenWindow(m_windows.FindValueByKey(nId, true)->GetWindowId());
    }
    else
    {
        CIFWnd* pNpcWindow = GetNpcWindow();
        if ( pNpcWindow->IsVisible() )
        {
            pNpcWindow->SetVisible(0);
        }
        else if ( m_windows.FindValueByKey(WND_SKILL_WITHDRAWAL, true) )   // inlined 0x799570
        {
            ToggleSkillWithdrawalWnd(0, 0);
            CIFWnd* pBox = m_windows.FindValueByKey(CONTROL_MESSAGE_BOX, true);
            if ( pBox && pBox->IsKindOf(&g_CIFSkillRemovalBoxRuntimeClass) && pBox->IsVisible() )
                pBox->SetVisible(0);
        }
    }
    m_set4FC.clear();
    m_by7B4 = 0;   // inline 0x7992D0
}

// 0x79E490: open the game guide (created hidden the first time) at topic nTopic; bShow shows it.
void CGInterface::ShowGameGuideTopic(int nTopic, int bShow)
{
    if ( !m_windows.FindValueByKey(WND_GAME_GUIDE, true) )
    {
        ToggleGameGuideWnd(1);
        m_windows.FindValueByKey(WND_GAME_GUIDE, true)->SetVisible(0);
    }
    static_cast<CIFGameGuide*>(m_windows.FindValueByKey(WND_GAME_GUIDE, true))->SetSidePanelState((BYTE)nTopic, 1);
    m_windows.FindValueByKey(WND_GAME_GUIDE, true)->SetVisible(bShow != 0);
}

// 0x79E510: create (layout section "TradeInfo") and show the trade information window (159) centred;
// close it and destroy its controls.
void CGInterface::ToggleTradeInfoWnd(BYTE bOpen)
{
    if ( bOpen )
    {
        if ( m_windows.FindValueByKey(WND_TRADE_INFO, true) )   // inlined 0x799930
            return;
        m_windows.CreateControlsFromLayout(LString("TradeInfo"), this);
        CIFWnd* pWnd = m_windows.FindValueByKey(WND_TRADE_INFO, true);
        CenterWndAndSavePosition(WND_TRADE_INFO, NULL);
        pWnd->SetVisible(1);
        OnWndToggled(pWnd);
    }
    else
    {
        OnWndToggled(m_windows.FindValueByKey(WND_TRADE_INFO, true));
        m_windows.DestroyControlsFromLayout(LString("TradeInfo"));
    }
}

// 0x79F690: the help key: close the game guide (and toggle the system menu's state) or open it.
void CGInterface::ToggleHelpWindow()
{
    CIFWnd* pWnd;
    if ( m_windows.FindValueByKey(WND_GAME_GUIDE, true) )
    {
        ToggleGameGuideWnd(0);
        pWnd = m_windows.FindValueByKey(WND_SYSTEM_MENU, true);
    }
    else
    {
        ToggleGameGuideWnd(1);
        pWnd = m_windows.FindValueByKey(WND_GAME_GUIDE, true);
    }
    OnWndToggled(pWnd);
}

// 0x79F6F0: create the game guide hidden when missing; a topic nTopic opens it there (game option 0x19)
// or shows the event guide icon of the alarm guide manager at that state.
void CGInterface::ShowGameGuideOrIcon(int nTopic, int /*nUnused*/)
{
    if ( !m_windows.FindValueByKey(WND_GAME_GUIDE, true) )
    {
        ToggleGameGuideWnd(1);
        m_windows.FindValueByKey(WND_GAME_GUIDE, true)->SetVisible(0);
    }
    if ( !nTopic )
        return;
    if ( g_Game.m_gameOptions.byOption19 == 1 )
    {
        ShowGameGuideTopic(nTopic, 1);
    }
    else
    {
        CGWnd* pIcon = static_cast<CAlramGuideMgrWnd*>(m_windows.FindValueByKey(CONTROL_ALARM_GUIDE, true))->GetOrCreateGuideWindow(GUIDE_ICON_EVENT);
        static_cast<CIFEventGuide*>(pIcon)->SetGuideState(nTopic);
    }
}

// --- the interface timers (OnTimer) ---

namespace
{
    // The cursors of the object under the mouse (SetBaseValue).
    const int   CURSOR_ATTACK               = 151;
    const int   CURSOR_TALK                 = 152;
    const int   CURSOR_PICK_UP              = 153;
    const int   CURSOR_PICK_UP_PRESSED      = 154;   // the left button is down
    const int   CURSOR_PLAYER_ATTACK        = 160;   // a player that may be attacked
    const int   CURSOR_TELEPORT             = 161;
    const int   CURSOR_STALL                = 163;
    // CCharacterDependentData::GetGuildRelationshipCode in a fortress war.
    const int   GUILD_RELATION_ALLY_201     = 201;
    const int   GUILD_RELATION_ENEMY_202    = 202;
    const int   GUILD_RELATION_ALLY_203     = 203;
    const int   GUILD_RELATION_ENEMY_204    = 204;
    const BYTE  EVENT_TEAM_NONE             = 0xFF;
    const BYTE  OBJECT_KIND_4               = 4;     // CICharactor::GetObjectKind of the local player
    const DWORD DISPLAY_FLAG_HOVER          = 1;     // CIGIDObject::m_dwDisplayFlags under the mouse

    const int   SLOT_FRAME_COUNT            = 17;    // TIMER_SLOT_FRAME cycles 0..16
    const DWORD TIMER_SHAKE_START           = 4;     // StartCameraTween: the shake ends
    const DWORD TIMER_SHAKE_STEP            = 5;     // the next shake offset
    const DWORD TIMER_LOCAL_NAME            = 6;
    const DWORD TIMER_LOGOUT_END            = 11;
    const DWORD TIMER_AUTO_POTION_HP        = 14;
    const DWORD TIMER_AUTO_POTION_MP        = 15;
    const DWORD TIMER_AUTO_POTION_CURE      = 16;
    const DWORD TIMER_SPECIAL_STATE_6       = 20;
    const DWORD TIMER_64B                   = 21;
    const DWORD TIMER_CONQUER_TEXT          = 24;
    const DWORD CONQUER_TEXT_PERIOD_MS      = 5000;  // AddConquerString: one queued line every 5 s
    const DWORD TIMER_LETTER_SEND           = 25;
    const int   SHAKE_MODE_BOTH             = 0;     // m_adwTimerState[0]: both axes shake
    const int   SHAKE_MODE_Y                = 1;
    const int   SHAKE_MODE_X                = 2;
    const double SHAKE_UNITS_PER_OFFSET     = 100.0;
    const int   CAPE_BLINK_PERIOD           = 30;    // ticks of one checked / unchecked cycle
    const int   CAPE_BLINK_HALF             = 15;
    const WORD  PLAY_TIME_LIMIT             = 60000; // the play seconds stop counting there
    const int   SECONDS_PER_HOUR            = 3600;
    const int   PLAY_TIME_NOTICE_PERIOD     = 1800;  // a notice every half hour
    const int   PLAY_TIME_NOTICE_PERIOD_VN  = 900;   // language 1: every quarter hour when over time
    const DWORD LANGUAGE_1                  = 1;
    const DWORD LANGUAGE_5                  = 5;
    const int   CONQUER_LIST_ASSERT_LINE    = 2426;
    const char* const s_szConquerListEmpty  = "m_listConQuerStr.size() != 0";
    const int   SYSMSG_TYPE_TIP             = 6;

    // The cursor of a guild relation (201 / 203: the default one, 202 / 204: attack); 0 for others.
    int CursorOfGuildRelation(int nRelation)
    {
        switch ( nRelation )
        {
        case GUILD_RELATION_ALLY_201:
        case GUILD_RELATION_ALLY_203:
            return CURSOR_DEFAULT_GAME;
        case GUILD_RELATION_ENEMY_202:
        case GUILD_RELATION_ENEMY_204:
            return CURSOR_ATTACK;
        default:
            return 0;
        }
    }

    // The fortress war relation of the guild of pUser (0 without a guild record or guild).
    int GuildRelationOfUser(CICUser* pUser)
    {
        SGuildRecord* pGuild = pUser->GetGuild();
        if ( !pGuild || !pGuild->dwGuildId )
            return 0;
        return g_charDependentData.GetGuildRelationshipCode(pGuild->dwGuildId);
    }

    // One tick of a free-PVP cape timer: while ticks are left the cape box blinks (checked for the
    // first half of every 30 ticks) and one tick is used.
    template <typename TSetChecked>
    void BlinkCape(CGInterface* pInterface, TSetChecked pfnSetChecked)
    {
        if ( pInterface->m_nCapeBlinkTicks > 0 )
        {
            const BYTE bChecked = (pInterface->m_nCapeBlinkTicks % CAPE_BLINK_PERIOD < CAPE_BLINK_HALF) ? 1 : 0;
            if ( g_pCGInterface->GetFrPvpWnd() && g_pCGInterface->GetFrPvpWnd()->GetCapeButtons() )
                (g_pCGInterface->GetFrPvpWnd()->GetCapeButtons()->*pfnSetChecked)(bChecked);
            --pInterface->m_nCapeBlinkTicks;
        }
    }
}

// 0x789820 (slot 5)
void CGInterface::OnTimer(DWORD dwTimerId)
{
    wchar_t szText[512];
    switch ( dwTimerId )
    {
    case TIMER_CURSOR_PICK:
    {
        // The cursor follows the object under the mouse.
        FindWindowsAtPoint(g_pControler->m_nMouseX, g_pControler->m_nMouseY, &m_listHoverWindows);
        UpdateCameraCollision(0);
        if ( CIEntity* pPrevious = g_pEntityManager->FindEntity(m_dwHoverEntityId) )
            static_cast<CIGIDObject*>(pPrevious)->m_dwDisplayFlags = 0;
        if ( CGWnd::GetHoverWindow() != this )
        {
            SetBaseValue(CURSOR_DEFAULT_GAME);
            return;
        }
        CIGIDObject* pObject = PickObjectAtScreenPosition(g_pControler->m_nMouseX, g_pControler->m_nMouseY, 0);
        if ( !pObject )
        {
            SetBaseValue(CURSOR_DEFAULT_GAME);
            return;
        }
        m_dwHoverEntityId = pObject->m_dwEntityId;
        pObject->m_dwDisplayFlags = DISPLAY_FLAG_HOVER;

        const void* pClass = pObject->GetClassMetadataAddress();
        if ( pClass == &g_CIItemRuntimeClass )
        {
            SetBaseValue(g_pControler->IsMouseButtonDown(0) ? CURSOR_PICK_UP_PRESSED : CURSOR_PICK_UP);
            return;
        }
        if ( pClass == &g_CITeleportGateRuntimeClass )
        {
            SetBaseValue(CURSOR_TELEPORT);
            return;
        }
        if ( pClass == &g_CICUserRuntimeClass )
        {
            CICUser* pUser = static_cast<CICUser*>(pObject);
            const int bForce = GetKeyState(VK_MENU) & 0x8000;
            int nCursor;
            if ( !g_charDependentData.HasPartyMemberNamed(pUser->m_strName) && pUser->CanAttack(bForce) )
                nCursor = CURSOR_PLAYER_ATTACK;
            else
                nCursor = pUser->m_byStance != kStanceStall ? CURSOR_DEFAULT_GAME : CURSOR_STALL;
            if ( g_GlobalDataManager.IsFortressWarActive(g_pLocalPlayer->QuerySiegeFortress()) )
            {
                if ( g_charDependentData.HasPartyMemberNamed(pUser->m_strName) )
                    nCursor = CURSOR_DEFAULT_GAME;
                else if ( const int nRelationCursor = CursorOfGuildRelation(GuildRelationOfUser(pUser)) )
                    nCursor = nRelationCursor;
            }
            // in a team event the other team is attacked
            if ( g_pLocalPlayer->m_byEventTeam != EVENT_TEAM_NONE )
                nCursor = g_pLocalPlayer->m_byEventTeam != pUser->m_byEventTeam ? CURSOR_ATTACK : CURSOR_DEFAULT_GAME;
            SetBaseValue(nCursor);
            return;
        }
        if ( pClass == &g_CICMonsterRuntimeClass )
        {
            if ( !g_pLocalPlayer )
                return;
            CICMonster* pMonster = static_cast<CICMonster*>(pObject);
            if ( !pMonster->IsSelectableForLocalJob()
                 || pMonster->m_customFlags.find(kCustomFlagAttackable) == pMonster->m_customFlags.end() )
            {
                SetBaseValue(CURSOR_DEFAULT_GAME);
                return;
            }
            // a job monster of the own side (job kind 4) is not attacked
            if ( g_pLocalPlayer->GetObjectKind() == OBJECT_KIND_4 )
            {
                const STypeID typeId(pMonster->m_pCharRecord->wTypeBits);
                if ( typeId.IsTypeId_1_2_1_2() || typeId.IsTypeId_1_2_1_3() )
                {
                    SetBaseValue(CURSOR_DEFAULT_GAME);
                    return;
                }
            }
            SetBaseValue(CURSOR_ATTACK);
            return;
        }
        if ( pClass == &g_CICMonsterNPCRuntimeClass )
        {
            if ( !g_pLocalPlayer )
                return;
            CICMonsterNPC* pMonster = static_cast<CICMonsterNPC*>(pObject);
            if ( pMonster->IsSelectableForLocalJob()
                 && pMonster->m_customFlags.find(kCustomFlagAttackable) != pMonster->m_customFlags.end() )
                SetBaseValue(CURSOR_ATTACK);
            else
                SetBaseValue(CURSOR_DEFAULT_GAME);
            return;
        }
        if ( pClass == &g_CICCosRuntimeClass )
        {
            CICCos* pCos = static_cast<CICCos*>(pObject);
            const int bForce = GetKeyState(VK_MENU) & 0x8000;
            const SCOSInfo* pOwnCos = g_pLocalPlayer->GetCosDataMgr()->FindCos(pCos->m_dwGID);
            if ( g_pLocalPlayer )
                SetBaseValue(!pOwnCos && pCos->CanAttack(bForce) ? CURSOR_PLAYER_ATTACK : CURSOR_DEFAULT_GAME);
            // in a fortress war the owner's guild decides
            CIGIDObject* pOwner = CIGIDObject::GetGidObject(pCos->m_dwOwnerGID);
            if ( !pOwner || !g_GlobalDataManager.IsFortressWarActive(g_pLocalPlayer->QuerySiegeFortress()) )
                return;
            if ( const int nRelationCursor = CursorOfGuildRelation(GuildRelationOfUser(static_cast<CICUser*>(pOwner))) )
                SetBaseValue(nRelationCursor);
            return;
        }
        if ( pClass == &g_CICNPCRuntimeClass )
        {
            SetBaseValue(CURSOR_TALK);
            return;
        }
        if ( pClass == &g_CICATStructRuntimeClass )
        {
            CICATStruct* pStruct = static_cast<CICATStruct*>(pObject);
            const STypeID typeId = g_GlobalDataManager.GetTIDFromObjectID(pStruct->m_dwRefObjId);
            if ( !g_GlobalDataManager.IsFortressWarActive(g_pLocalPlayer->QuerySiegeFortress()) || !pStruct->m_dwUnknown450 )
            {
                SetBaseValue(CURSOR_DEFAULT_GAME);
            }
            else if ( const DWORD dwOwnGuildId = g_pLocalPlayer->GetGuildId() )
            {
                if ( g_charDependentData.IsSiegeGuild(dwOwnGuildId) )
                {
                    // the besiegers attack the fortress gates
                    SetBaseValue(typeId.IsTypeId_1_2_5_5() ? CURSOR_ATTACK : CURSOR_DEFAULT_GAME);
                }
                else if ( !typeId.IsTypeId_1_2_5_5() )
                {
                    SetBaseValue(CURSOR_ATTACK);
                }
                else
                {
                    switch ( g_charDependentData.GetGuildRelationshipCode(pStruct->GetGuildId()) )
                    {
                    case GUILD_RELATION_ALLY_203:
                        SetBaseValue(CURSOR_DEFAULT_GAME);
                        return;
                    case GUILD_RELATION_ENEMY_204:
                        SetBaseValue(CURSOR_ATTACK);
                        return;
                    default:
                        break;
                    }
                }
            }
            // an open or broken structure is no target
            if ( pStruct->IsOpen() || pStruct->IsBroken() )
            {
                pStruct->m_dwDisplayFlags = 0;
                SetBaseValue(CURSOR_DEFAULT_GAME);
            }
            return;
        }
        if ( pClass == &g_CICGuardRuntimeClass )
        {
            CICGuard* pGuard = static_cast<CICGuard*>(pObject);
            g_GlobalDataManager.GetTIDFromObjectID(pGuard->m_dwRefObjId);   // (result unused)
            if ( !g_GlobalDataManager.IsFortressWarActive(g_pLocalPlayer->QuerySiegeFortress()) )
            {
                SetBaseValue(CURSOR_DEFAULT_GAME);
                return;
            }
            if ( !g_pLocalPlayer->GetGuildId() )
                return;
            if ( const int nRelationCursor = CursorOfGuildRelation(g_charDependentData.GetGuildRelationshipCode(pGuard->GetGuildId())) )
                SetBaseValue(nRelationCursor);
        }
        return;
    }

    case TIMER_MESSAGE_TIP:
        // A tip line in the system message window (game option 0).
        if ( g_Game.m_gameOptions.abOption00[0] )
        {
            const LWString strKey = m_pMessageTip->GetRandomText();
            if ( !strKey.empty() )
                ShowSystemMessageByType(SYSMSG_TYPE_TIP, g_TextStringManager.GetText(strKey)->c_str());
        }
        return;

    case TIMER_SLOT_FRAME:
        // The next frame of the slot warnings (durability, inventory, equipment, quick bar).
        if ( ++m_nSlotFrame >= SLOT_FRAME_COUNT )
            m_nSlotFrame = 0;
        static_cast<CIFDurabilityErr*>(m_windows.FindValueByKey(WND_EQUIP_34, true))->SetWarningState(m_nSlotFrame);
        GetMainPopup()->GetInventory()->SetSlotTooltipContext(m_nSlotFrame);
        GetMainPopup()->GetEquipment()->SetSlotTooltipContext(m_nSlotFrame);
        if ( GetUnderMenuBar() )
            GetUnderMenuBar()->SetShortcutState(m_nSlotFrame);
        return;

    case TIMER_SHAKE_START:
        // The camera shake ends.
        KillTimer(TIMER_SHAKE_STEP);
        KillTimer(TIMER_SHAKE_START);
        m_f418 = 0.0f;
        m_dw420 = 0;
        m_f41C = 0.0f;
        m_by424 = 0;
        return;

    case TIMER_SHAKE_STEP:
    {
        // The shake amplitude decays with the time since this timer last fired (the share of the
        // shake duration); a random offset of it on the shaking axes.
        const DWORD dwElapsed = g_dwFrameTime - CObjChild::s_pCurrentTimer->dwLastFireTime;
        const float fProgress = (float)((double)dwElapsed / (double)m_adwTimerState[1]);
        m_adwTimerState[3] -= (DWORD)(__int64)(fProgress * (double)m_dw420);
        if ( m_adwTimerState[3] < 1 )
            m_adwTimerState[3] = 1;
        const DWORD dwAmplitude = m_adwTimerState[3];
        switch ( m_adwTimerState[0] )
        {
        case SHAKE_MODE_BOTH:
        {
            const int nOffsetX = (int)(rand() % (2 * dwAmplitude) - dwAmplitude);
            const int nOffsetY = (int)(rand() % (2 * dwAmplitude) - dwAmplitude);
            m_f418 = (float)(nOffsetX / SHAKE_UNITS_PER_OFFSET);
            m_f41C = (float)(nOffsetY / SHAKE_UNITS_PER_OFFSET);
            break;
        }
        case SHAKE_MODE_Y:
            m_f41C = (float)((int)(rand() % (2 * dwAmplitude) - dwAmplitude) / SHAKE_UNITS_PER_OFFSET);
            break;
        case SHAKE_MODE_X:
            m_f418 = (float)((int)(rand() % (2 * dwAmplitude) - dwAmplitude) / SHAKE_UNITS_PER_OFFSET);
            break;
        }
        return;
    }

    case TIMER_LOCAL_NAME:
        KillTimer(TIMER_LOCAL_NAME);
        g_charDependentData.SetLocalName(L"");
        return;

    case TIMER_HEADING_MOVE:
        // The move along a heading ends when the approach has nothing to steer.
        if ( !m_navDeadreckon.ComputeApproachDirection() )
            KillTimer(TIMER_HEADING_MOVE);
        return;

    case TIMER_LOGOUT_COUNTDOWN:
        if ( (int)m_dwCountdownDeadline > 0 )
            --m_dwCountdownDeadline;
        if ( !m_dwCountdownDeadline )
            KillTimer(TIMER_LOGOUT_COUNTDOWN);
        if ( (int)m_dwCountdownDeadline > 0 )
        {
            swprintf_s(szText, 256, g_TextStringManager.GetText(L"UIIT_MSG_LOGOUT_REMAIN_TIME")->c_str(),
                       m_dwCountdownDeadline);
            const LWString strText(szText);
            ShowNotificationIfNonEmpty(&strText);
            ShowSystemMessageByType(0, szText);
        }
        return;

    case TIMER_ITEM_MOVE_PENDING:
        KillTimer(TIMER_ITEM_MOVE_PENDING);
        g_pCGInterface->SetItemMovePending(0);
        return;

    case TIMER_LOGOUT_END:
        KillTimer(TIMER_LOGOUT_END);
        m_bCountdownActive = 1;
        LeaveGame();
        return;

    case TIMER_SECOND:
    {
        // The item windows refresh their changed items (the durations).
        GetMainPopup()->GetInventory()->RefreshChangedItems();
        GetMainPopup()->GetEquipment()->RefreshChangedItems();
        if ( GetUnderMenuBar() )
            GetUnderMenuBar()->RefreshShortcutTooltips();
        if ( m_windows.FindValueByKey(WND_STORAGE, true) )
            static_cast<CIFStorageRoom*>(m_windows.FindValueByKey(WND_STORAGE, true))->RefreshChangedItems();
        if ( m_windows.FindValueByKey(WND_STALL, true) )
            static_cast<CIFStall*>(m_windows.FindValueByKey(WND_STALL, true))->ConsumeItemCharges();
        if ( m_windows.FindValueByKey(WND_EXCHANGE, true) )
            static_cast<CIFExchange*>(m_windows.FindValueByKey(WND_EXCHANGE, true))->ConsumeItemCharges();

        // The play time notices of the fatigue system (Vietnam texts).
        const WORD wSeconds = m_wPlaySeconds;
        if ( wSeconds && wSeconds < PLAY_TIME_LIMIT )
        {
            LWString strWarning;
            const int nHours = wSeconds / SECONDS_PER_HOUR;
            const int nMinutes = wSeconds % SECONDS_PER_HOUR / 60;
            const BYTE* pbyHours = GetFatigueThresholds();
            const int nOverHours = pbyHours[1];
            const int nFirstLimit = SECONDS_PER_HOUR * pbyHours[0];
            const int nSecondLimit = SECONDS_PER_HOUR * pbyHours[1];
            switch ( ClassifyFatigueTime(pbyHours, wSeconds) )
            {
            case 0:
                if ( nFirstLimit != wSeconds && !(wSeconds % PLAY_TIME_NOTICE_PERIOD) )
                {
                    ShowSystemMessageFormat(0, g_TextStringManager.GetText(L"UIIT_MSG_VIETNAM_MRSYSTEM_PLAYTIME")->c_str(),
                                            nHours, nMinutes);
                    swprintf_s(szText, 512, g_TextStringManager.GetText(L"UIIT_MSG_VIETNAM_MRSYSTEM_PLAYTIME_WARNING")->c_str(),
                               nHours, nMinutes);
                    strWarning = szText;
                }
                break;
            case 1:
                if ( wSeconds == nFirstLimit + 60
                     || (wSeconds != nSecondLimit && !(wSeconds % PLAY_TIME_NOTICE_PERIOD)) )
                {
                    ShowSystemMessageFormat(0, g_TextStringManager.GetText(L"UIIT_MSG_VIETNAM_MRSYSTEM_PLAYTIME_FOR_50")->c_str(),
                                            nHours, nMinutes);
                    swprintf_s(szText, 512, g_TextStringManager.GetText(L"UIIT_MSG_VIETNAM_MRSYSTEM_50_WARNING")->c_str(),
                               nHours, nMinutes);
                    strWarning = szText;
                }
                break;
            case 2:
            {
                bool bNotice = false;
                if ( g_Game.m_settings.dwLanguage == LANGUAGE_1 )
                    bNotice = wSeconds == nSecondLimit + 60 || !(wSeconds % PLAY_TIME_NOTICE_PERIOD_VN);
                else if ( g_Game.m_settings.dwLanguage == LANGUAGE_5 )
                    bNotice = wSeconds == nSecondLimit + 60 || !(wSeconds % PLAY_TIME_NOTICE_PERIOD);
                if ( bNotice )
                {
                    ShowSystemMessageFormat(0, g_TextStringManager.GetText(L"UIIT_MSG_VIETNAM_MRSYSTEM_OVERTIME")->c_str(),
                                            nOverHours);
                    swprintf_s(szText, 512, g_TextStringManager.GetText(L"UIIT_MSG_VIETNAM_MRSYSTEM_OVERTIME_WARNING")->c_str(),
                               nOverHours);
                    strWarning = szText;
                }
                break;
            }
            }
            if ( !strWarning.empty() )
                ShowNotificationIfNonEmpty(&strWarning);
        }
        if ( m_wPlaySeconds < PLAY_TIME_LIMIT )
            ++m_wPlaySeconds;
        return;
    }

    case TIMER_GUILD_WAR_END:
        if ( m_bTimer13Active )
            --m_bTimer13Active;
        if ( !m_bTimer13Active )
        {
            KillTimer(TIMER_GUILD_WAR_END);
            static_cast<CNIFGuildWnd*>(GetCommunityWnd())->GetHostileGuildWnd()->SetEndWarEnabled(1);
        }
        if ( m_bTimer13Active )
        {
            swprintf_s(szText, 256, g_TextStringManager.GetText(L"UIIT_MSG_GUILDWAR_END_COUNTDOWN")->c_str(),
                       m_bTimer13Active);
            const LWString strText(szText);
            ShowNotificationIfNonEmpty(&strText);
        }
        return;

    case TIMER_AUTO_POTION_HP:
        m_pAutoPotion->UpdateHealthPotion();
        return;
    case TIMER_AUTO_POTION_MP:
        m_pAutoPotion->UpdateManaPotion();
        return;
    case TIMER_AUTO_POTION_CURE:
        m_pAutoPotion->UpdateCurePotion();
        return;

    case TIMER_SPECIAL_STATE_6:
        g_pCGInterface->SendMessageByType(6, 0, 0, 0, 0, 1, 0);
        KillTimer(TIMER_SPECIAL_STATE_6);
        return;

    case TIMER_64B:
        m_by64B = 0;
        KillTimer(TIMER_64B);
        return;

    case TIMER_FORTRESS_REVIVE:
        if ( (int)m_dwCountdownValue > 0 )
            --m_dwCountdownValue;
        if ( !m_dwCountdownValue )
            KillTimer(TIMER_FORTRESS_REVIVE);
        // The original tests the logout countdown (+0x3A0) here.
        if ( (int)m_dwCountdownValue > 0 )
        {
            swprintf_s(szText, 256, g_TextStringManager.GetText(L"UIIT_MSG_FORT_REVIVE_COUNT")->c_str(),
                       m_dwCountdownValue);
            const LWString strText(szText);
            ShowNotificationIfNonEmpty(&strText);
        }
        return;

    case TIMER_23:
        if ( !g_GlobalDataManager.DecrementCounters() )
            SetTimer23(0);
        return;

    case TIMER_CONQUER_TEXT:
    {
        // The next queued fortress conquest line.
        if ( m_listConquerStrings.empty()
             && !BSAssertDialog(CONQUER_LIST_ASSERT_LINE, s_szSourceFile, s_szConquerListEmpty) )
        {
            __debugbreak();
        }
        const LWString strText = m_listConquerStrings.front();
        m_listConquerStrings.pop_front();
        g_pCGInterface->ShowNotificationIfNonEmpty(&strText);
        g_pCGInterface->ShowSystemMessageByType(0, strText.c_str());
        if ( m_listConquerStrings.empty() )
            KillTimer(TIMER_CONQUER_TEXT);
        return;
    }

    case TIMER_LETTER_SEND:
        KillTimer(TIMER_LETTER_SEND);
        static_cast<CNIFLetter*>(FindWnd177Child700())->EnableSendButtons(1);
        return;

    // The free-PVP cape timers: the box of the cape blinks; when the ticks ran out, the boxes are
    // enabled again.
    case TIMER_FR_PVP_FIRST:
        BlinkCape(this, &CNIFFreeBattlePvpSlot::SetRedCapeChecked);
        break;
    case TIMER_FR_PVP_FIRST + 1:
        BlinkCape(this, &CNIFFreeBattlePvpSlot::SetGrayCapeChecked);
        break;
    case TIMER_FR_PVP_FIRST + 2:
        BlinkCape(this, &CNIFFreeBattlePvpSlot::SetBlueCapeChecked);
        break;
    case TIMER_FR_PVP_FIRST + 3:
        BlinkCape(this, &CNIFFreeBattlePvpSlot::SetWhiteCapeChecked);
        break;
    case TIMER_FR_PVP_LAST:
        BlinkCape(this, &CNIFFreeBattlePvpSlot::SetYellowCapeChecked);
        break;

    default:
        return;
    }

    // (the cape timers only)
    if ( m_nCapeBlinkTicks )
        return;
    KillTimer(dwTimerId);
    if ( g_pCGInterface->GetFrPvpWnd() && g_pCGInterface->GetFrPvpWnd()->GetCapeButtons() )
        g_pCGInterface->GetFrPvpWnd()->GetCapeButtons()->SetCapeChecksEnabled(1);
}

// 0x785130
void CGInterface::AddConquerString(LWString strText)
{
    m_listConquerStrings.push_back(strText);
    if ( m_listConquerStrings.size() == 1 )
        AddTimer(TIMER_CONQUER_TEXT, CONQUER_TEXT_PERIOD_MS);
}
