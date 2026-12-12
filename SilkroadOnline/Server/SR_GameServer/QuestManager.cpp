#include "SR_GameServer/GObj.h"

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"

#include "SR_GameServer/QuestManager.h"
#include "ServerCommon/RefRecords.h"            // RefQuest
#include "ServerCommon/ReferenceData.h"         // CReferenceData::m_mapQuest
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"

// IGObj (vftable 0xAE78F4): the stubs of the interface. Each logs its text with the TypeID
// (slot 4) and asserts; a stub that only an object type supports is never meant to run. The
// return values are the ones the stubs leave in eax: 0 (xor eax / ax / al) where the original
// clears it, otherwise the result of BSAssertFail (the original returns after the call
// without touching eax). Slots 68 / 69 / 188 share the bodies of slots 66 / 67 / 182 in the
// original (the same text); they are separate functions here.

// ---------------------------------------------------------------------------------------------
// Defined elsewhere

#define IGOBJ_E(name) "## Illegal ##  IGObj::" name " Entered! TypeID: %u"

#define IGOBJ_LOG(text) LogPrintf(0x2000001, text, GetTypeID())

// Logs, asserts and returns 0.
#define IGOBJ_STUB_Z(type, name, params, text)                                              \
    type IGObj::name params                                                                 \
    {                                                                                       \
        IGOBJ_LOG(text);                                                                    \
        BSAssertFail();                                                                     \
        return 0;                                                                           \
    }

// Logs, asserts and returns what the assert returned.
#define IGOBJ_STUB_A(type, name, params, text)                                              \
    type IGObj::name params                                                                 \
    {                                                                                       \
        IGOBJ_LOG(text);                                                                    \
        return (type)(INT_PTR)BSAssertFail();                                               \
    }

// Logs and asserts.
#define IGOBJ_STUB_V(name, params, text)                                                    \
    void IGObj::name params                                                                 \
    {                                                                                       \
        IGOBJ_LOG(text);                                                                    \
        BSAssertFail();                                                                     \
    }

// The data IGObj::GetWorldLayerData returns (0xD6DD80, zero, nothing else uses it).
static DWORD s_adwIllegalWorldLayerData[4];

// IGObj::vf05 (0x57D700): logs without an assert; the position becomes world 1, region 1.
GOBJ_POSITION* IGObj::GetWorldID(GOBJ_POSITION* pOut)
{
    IGOBJ_LOG(IGOBJ_E("GetWorldID"));
    pOut->wGameWorldID = 1;
    pOut->wRegionID = 1;
    return pOut;
}

// IGObj::vf65 (0x57E180): the parameter is logged too; returns 0.0.
float IGObj::GetParam(WORD wParam)
{
    LogPrintf(0x2000001, "## Illegal ##  IGObj::GetParam(%d) Entered! TypeID: %u", wParam,
              GetTypeID());
    BSAssertFail();
    return 0.0f;
}

// IGObj::vf106 (0x57E810): returns the first argument.
INT_PTR IGObj::GetQuestEndDate(DWORD_PTR dwArg1, DWORD dwArg2)
{
    IGOBJ_LOG(IGOBJ_E("GetQuestEndDate"));
    BSAssertFail();
    return (int)dwArg1;
}

// IGObj::vf150 (0x57D5D0)
__int64* IGObj::GetWorldLayerData(const char* pszName)
{
    IGOBJ_LOG(IGOBJ_E("GetWorldLayerData"));
    BSAssertFail();
    return (__int64*)s_adwIllegalWorldLayerData;
}

// IGObj::vf152 (0x57D600): an empty map (0xD6DD90, built on the first call after the log,
// destroyed at exit by 0xAD2070).
GObjUserMap* IGObj::GetInstanceWorldUsers()
{
    IGOBJ_LOG(IGOBJ_E("GetInstanceWorldUsers"));
    static GObjUserMap s_mapUsers;
    BSAssertFail();
    return &s_mapUsers;
}

// The other slots (slot, address).
IGOBJ_STUB_Z(DWORD, GetRefObjID, (), IGOBJ_E("GetRefObjID"))                           // 1 0x57D480

IGOBJ_STUB_Z(DWORD, GetJID, (), IGOBJ_E("GetJID"))                                     // 2 0x57D4B0

IGOBJ_STUB_Z(DWORD, GetGameID, (), IGOBJ_E("GetGameID"))                               // 3 0x57D4E0

IGOBJ_STUB_Z(WORD, GetTypeID, (), IGOBJ_E("GetTypeID"))                                // 4 0x57D510

IGOBJ_STUB_Z(BOOL, IsChar, (), IGOBJ_E("IsChar"))                                      // 6 0x57D730

IGOBJ_STUB_Z(BOOL, IsPC, (), IGOBJ_E("IsPC"))                                          // 7 0x57D760

IGOBJ_STUB_Z(BOOL, IsNPC, (), IGOBJ_E("IsNPC"))                                        // 8 0x57D790

IGOBJ_STUB_Z(BOOL, IsNPCNPC, (), IGOBJ_E("IsNPCNPC"))                                  // 9 0x57D7C0

IGOBJ_STUB_Z(BOOL, IsMonster, (), IGOBJ_E("IsMonster"))                               // 10 0x57D7F0

IGOBJ_STUB_Z(BOOL, IsCOS, (), IGOBJ_E("IsCOS"))                                       // 11 0x57D820

IGOBJ_STUB_Z(BOOL, IsCart, (), IGOBJ_E("IsCart"))                                     // 12 0x57ECC0

IGOBJ_STUB_Z(BOOL, IsVehicle, (), IGOBJ_E("IsVehicle"))                               // 13 0x57ECF0

IGOBJ_STUB_Z(BOOL, IsPet, (), IGOBJ_E("IsPet"))                                       // 14 0x57D850

IGOBJ_STUB_Z(BOOL, IsMercenary, (), IGOBJ_E("IsMercenary"))                           // 15 0x57D880

IGOBJ_STUB_Z(BOOL, IsAttackableCOS, (), IGOBJ_E("IsAttackableCOS"))                   // 16 0x57D8B0

IGOBJ_STUB_Z(BOOL, IsStruct, (), IGOBJ_E("IsStruct"))                                 // 17 0x57D8E0

IGOBJ_STUB_Z(BOOL, IsItem, (), IGOBJ_E("IsItem"))                                     // 18 0x57D910

IGOBJ_STUB_Z(BOOL, IsExpendables, (), IGOBJ_E("IsExpendables"))                       // 19 0x57D940

IGOBJ_STUB_Z(BOOL, IsContainerItem, (), IGOBJ_E("IsContainerItem"))                   // 20 0x57DB80

IGOBJ_STUB_Z(BOOL, IsContainerSummonerItem, (), IGOBJ_E("IsContainerSummonerItem"))   // 21 0x57DBB0

IGOBJ_STUB_Z(BOOL, IsSpecialty, (), IGOBJ_E("IsSpecialty"))                           // 22 0x57ED20

IGOBJ_STUB_Z(BOOL, IsPotion, (), IGOBJ_E("IsPotion"))                                 // 23 0x57D970

IGOBJ_STUB_Z(BOOL, IsScroll, (), IGOBJ_E("IsScroll"))                                 // 24 0x57D9A0

IGOBJ_STUB_Z(BOOL, IsBullet, (), IGOBJ_E("IsBullet"))                                 // 25 0x57D9D0

IGOBJ_STUB_Z(BOOL, IsArrow, (), IGOBJ_E("IsArrow"))                                   // 26 0x57DA00

IGOBJ_STUB_Z(BOOL, IsBolt, (), IGOBJ_E("IsBolt"))                                     // 27 0x57DA30

IGOBJ_STUB_Z(BOOL, IsHPPotion, (), IGOBJ_E("IsHPPotion"))                             // 28 0x57DA60

IGOBJ_STUB_Z(BOOL, IsMPPotion, (), IGOBJ_E("IsMPPotion"))                             // 29 0x57DA90

IGOBJ_STUB_Z(BOOL, IsElixir, (), IGOBJ_E("IsElixir"))                                 // 30 0x57DAC0

IGOBJ_STUB_Z(BOOL, IsGold, (), IGOBJ_E("IsGold"))                                     // 31 0x57DAF0

IGOBJ_STUB_Z(BOOL, IsTownPortal, (), IGOBJ_E("IsTownPortal"))                         // 32 0x57DB20

IGOBJ_STUB_Z(BOOL, IsEquip, (), IGOBJ_E("IsEquip"))                                   // 33 0x57DB50

IGOBJ_STUB_Z(BOOL, IsWeapon, (), IGOBJ_E("IsWeapon"))                                 // 34 0x57DBE0

IGOBJ_STUB_Z(BOOL, IsShield, (), IGOBJ_E("IsShield"))                                 // 35 0x57DC10

IGOBJ_STUB_Z(BOOL, IsAccessory, (), IGOBJ_E("IsAccessory"))                           // 36 0x57DC40

IGOBJ_STUB_Z(BOOL, IsTeleportGate, (), IGOBJ_E("IsTeleportGate"))                     // 37 0x57DC70

IGOBJ_STUB_Z(BOOL, IsRobe, (), IGOBJ_E("IsRobe"))                                     // 38 0x57DCA0

IGOBJ_STUB_Z(BOOL, IsArmor, (), IGOBJ_E("IsArmor"))                                   // 39 0x57DCD0

IGOBJ_STUB_Z(BOOL, IsBow, (), IGOBJ_E("IsBow"))                                       // 40 0x57DD00

IGOBJ_STUB_Z(BOOL, IsCrossBow, (), IGOBJ_E("IsCrossBow"))                             // 41 0x57DD30

IGOBJ_STUB_Z(BOOL, IsSummonScroll, (), IGOBJ_E("IsSummonScroll"))                     // 42 0x57DD60

IGOBJ_STUB_Z(BOOL, IsReinforceRecipe, (), IGOBJ_E("IsReinforceRecipe"))               // 43 0x57DD90

IGOBJ_STUB_Z(BOOL, IsReinforceProbUP, (), IGOBJ_E("IsReinforceProbUP"))               // 44 0x57DDC0

IGOBJ_STUB_Z(BOOL, IsFreeBattleEquip, (), IGOBJ_E("IsFreeBattleEquip"))               // 45 0x57DDF0

IGOBJ_STUB_Z(BOOL, IsQuest_n_EventItem, (), IGOBJ_E("IsQuest_n_EventItem"))           // 46 0x57DE20

IGOBJ_STUB_Z(BOOL, IsCashItem, (), IGOBJ_E("IsCashItem"))                             // 47 0x57DE50

IGOBJ_STUB_Z(int, CanTrade, (), IGOBJ_E("CanTrade"))                                  // 49 0x57DE80

IGOBJ_STUB_Z(int, CanSell, (), IGOBJ_E("CanSell"))                                    // 50 0x57DEB0

IGOBJ_STUB_Z(int, CanBorrow, (), IGOBJ_E("CanBorrow"))                                // 51 0x57DEE0

IGOBJ_STUB_Z(int, CanDrop, (), IGOBJ_E("CanDrop"))                                    // 52 0x57DF10

IGOBJ_STUB_Z(int, CanPick, (), IGOBJ_E("CanPick"))                                    // 53 0x57DF40

IGOBJ_STUB_Z(int, CanRepair, (), IGOBJ_E("CanRepair"))                                // 54 0x57DF70

IGOBJ_STUB_Z(int, CanRevive, (), IGOBJ_E("CanRevive"))                                // 55 0x57DFA0

IGOBJ_STUB_Z(int, CanUse, (), IGOBJ_E("CanUse"))                                      // 56 0x57DFD0

IGOBJ_STUB_Z(int, CanThrow, (), IGOBJ_E("CanThrow"))                                  // 57 0x57E000

IGOBJ_STUB_Z(const char*, GetCodeName, (), IGOBJ_E("GetCodeName"))                    // 58 0x57E030

IGOBJ_STUB_Z(const char*, GetCharName, (), IGOBJ_E("GetCharName"))                    // 59 0x57E060

IGOBJ_STUB_Z(const char*, GetNickName, (), IGOBJ_E("GetNickName"))                    // 60 0x57E090

IGOBJ_STUB_A(INT_PTR, GetPosInfo, (void*), IGOBJ_E("GetPosInfo"))  // 61 0x57E0C0

IGOBJ_STUB_Z(BYTE, GetLifeState, (), IGOBJ_E("GetLifeState"))                         // 62 0x57E0F0

IGOBJ_STUB_Z(BYTE, GetMotionState, (), IGOBJ_E("GetMotionState"))                     // 63 0x57E120

IGOBJ_STUB_Z(BYTE, GetBodyMode, (), IGOBJ_E("GetBodyMode"))                           // 64 0x57E150

IGOBJ_STUB_Z(int, GetCurHP, (), IGOBJ_E("GetCurHP"))                                  // 66 0x57E1B0

IGOBJ_STUB_Z(int, GetCurMP, (), IGOBJ_E("GetCurMP"))                                  // 67 0x57E1E0

IGOBJ_STUB_Z(int, GetMaxHP, (), IGOBJ_E("GetCurHP"))            // 68 0x57E1B0 (the body of slot 66)

IGOBJ_STUB_Z(int, GetMaxMP, (), IGOBJ_E("GetCurMP"))            // 69 0x57E1E0 (the body of slot 67)

IGOBJ_STUB_Z(BYTE, IsTargeting, (), IGOBJ_E("IsTargeting"))                           // 70 0x57D570

IGOBJ_STUB_Z(BYTE, GetJobState, (), IGOBJ_E("GetJobState"))                           // 71 0x57E210

IGOBJ_STUB_Z(BYTE, GetTeleportState, (), IGOBJ_E("GetTeleportState"))                 // 72 0x57E240

IGOBJ_STUB_Z(BYTE, GetLevel, (), IGOBJ_E("GetLevel"))                                 // 73 0x57E270

IGOBJ_STUB_Z(BYTE, GetMaxLevel, (), IGOBJ_E("GetMaxLevel"))                           // 74 0x57E2A0

IGOBJ_STUB_Z(BYTE, GetMonsterClass, (), IGOBJ_E("GetMonsterClass"))                   // 75 0x57F290

IGOBJ_STUB_Z(int, GetPartyInfo, (DWORD_PTR), IGOBJ_E("GetPartyInfo"))  // 76 0x57F380

// 77 0x57E2D0
IGOBJ_STUB_Z(int, AttachCustomTeleportCapability, (DWORD_PTR),
             IGOBJ_E("AttachCustomTeleportCapability"))

// 78 0x57E300
IGOBJ_STUB_Z(void*, RegisterEventHandler, (DWORD, DWORD, DWORD), IGOBJ_E("RegisterEventHandler"))

// 79 0x57E330
IGOBJ_STUB_A(int, UnregisterEventHandler, (DWORD_PTR), IGOBJ_E("UnregisterEventHandler"))

// 80 0x57E390
IGOBJ_STUB_A(INT_PTR, RaiseEvent, (DWORD_PTR, DWORD, DWORD, DWORD_PTR), IGOBJ_E("RaiseEvent"))

IGOBJ_STUB_A(int, RaiseEvent2, (int, int, void*), IGOBJ_E("RaiseEvent"))              // 81 0x57E360

IGOBJ_STUB_A(int, SetEventResult, (DWORD), IGOBJ_E("SetEventResult"))                 // 82 0x57E3C0

// 83 0x57F1A0
IGOBJ_STUB_A(void*, RaiseEventSingle, (DWORD_PTR, DWORD, DWORD_PTR), IGOBJ_E("RaiseEventSingle"))

// 84 0x57E3F0
IGOBJ_STUB_Z(int, ShowMenu,
             (DWORD, DWORD, DWORD_PTR, DWORD_PTR, DWORD, DWORD_PTR, DWORD_PTR, DWORD),
             IGOBJ_E("ShowMenu"))

IGOBJ_STUB_V(TerminateMenu, (), IGOBJ_E("TerminateMenu"))                             // 85 0x57E420

IGOBJ_STUB_Z(INT_PTR, GetMenuContext, (), IGOBJ_E("GetMenuContext"))  // 86 0x57E450

IGOBJ_STUB_V(OutputChatMsg, (const char*, ...), IGOBJ_E("OutputChatMsg"))             // 87 0x57E480

IGOBJ_STUB_A(BOOL, SetCharName, (const char*), IGOBJ_E("SetCharName"))                // 88 0x57E4B0

// 89 0x57E4E0
IGOBJ_STUB_A(int, AddAvailableInteraction, (DWORD), IGOBJ_E("AddAvailableInteraction"))

IGOBJ_STUB_Z(int, CompareGold, (DWORD), IGOBJ_E("CompareGold"))                       // 90 0x57E510

IGOBJ_STUB_A(BOOL, OffsetGold, (__int64, int, int, int), IGOBJ_E("OffsetGold"))       // 91 0x57E540

// 92 0x57E570
IGOBJ_STUB_A(BOOL, OffsetExpPoint, (int, DWORD_PTR, int, int, int, INT_PTR),
             IGOBJ_E("OffsetExpPoint"))

IGOBJ_STUB_A(BOOL, OffsetSkillPoint, (DWORD, DWORD), IGOBJ_E("OffsetSkillPoint"))     // 93 0x57E5A0

IGOBJ_STUB_A(BOOL, GetGuildName, (std::string*), IGOBJ_E("GetGuildName"))             // 94 0x57E5D0

// 95 0x57E600
IGOBJ_STUB_Z(int, GetPCGuildMemberAverageLevel, (), IGOBJ_E("GetPCGuildMemberAverageLevel"))

// 96 0x57E630
IGOBJ_STUB_Z(int, GetPCGuildMemberHighestLevel, (), IGOBJ_E("GetPCGuildMemberHighestLevel"))

IGOBJ_STUB_Z(INT_PTR, GetQuestData, (DWORD), IGOBJ_E("GetQuestData"))  // 97 0x57E660

// 98 0x57E690
IGOBJ_STUB_Z(int, PrepareQuestData, (DWORD, DWORD, DWORD), IGOBJ_E("PrepareQuestData"))

// 99 0x57E6C0
IGOBJ_STUB_Z(int, PrepareClosedQuestData, (DWORD), IGOBJ_E("PrepareClosedQuestData"))

IGOBJ_STUB_Z(int, SaveClearQuestNow, (DWORD), IGOBJ_E("SaveClearQuestNow"))          // 100 0x57E6F0

IGOBJ_STUB_Z(BYTE, GetQuestStatus, (DWORD), IGOBJ_E("GetQuestStatus"))               // 101 0x57E720

// 102 0x57E750
IGOBJ_STUB_Z(BYTE, GetQuestStatusByName, (DWORD_PTR), IGOBJ_E("GetQuestStatusByName"))

// 103 0x57E780
IGOBJ_STUB_A(BOOL, UpdateQuestStatus, (DWORD, DWORD, DWORD, DWORD), IGOBJ_E("UpdateQuestStatus"))

IGOBJ_STUB_A(BOOL, SaveQuestNow, (DWORD), IGOBJ_E("SaveQuestNow"))                   // 104 0x57E7B0

// 105 0x57E7E0
IGOBJ_STUB_Z(WORD, GetQuestAchievementCount, (DWORD), IGOBJ_E("GetQuestAchievementCount"))

// 107 0x57E840
IGOBJ_STUB_Z(WORD, GetQuestAchievementCountByName, (DWORD_PTR),
             IGOBJ_E("GetQuestAchievementCountByName"))

// 108 0x57E870
IGOBJ_STUB_A(BOOL, AddQuestAchievementCount, (DWORD), IGOBJ_E("AddQuestAchievementCount"))

// 109 0x57E8A0
IGOBJ_STUB_A(BOOL, SetQuestAchievementCount, (DWORD, DWORD), IGOBJ_E("SetQuestAchievementCount"))

IGOBJ_STUB_Z(BYTE, GetRecvQuestCount, (), IGOBJ_E("GetRecvQuestCount"))              // 110 0x57F7D0

// 111 0x57E8D0
IGOBJ_STUB_A(BOOL, UpdateQuestContentsString, (DWORD, DWORD, DWORD_PTR, DWORD, DWORD, DWORD, DWORD,
             DWORD, DWORD), IGOBJ_E("UpdateQuestContentsString"))

// 112 0x57E900
IGOBJ_STUB_A(BOOL, UpdateQuestStartDataAll, (DWORD), IGOBJ_E("UpdateQuestStartDataAll"))

// 113 0x57E930
IGOBJ_STUB_A(BOOL, UpdateQuestTimeLimit, (DWORD, DWORD, DWORD, DWORD),
             IGOBJ_E("UpdateQuestTimeLimit"))

IGOBJ_STUB_A(BOOL, UpdateQuestNpcID, (DWORD, DWORD), IGOBJ_E("UpdateQuestNpcID"))    // 114 0x57E960

// 115 0x57E990
IGOBJ_STUB_A(BOOL, SendQuestEventMessage, (DWORD_PTR, DWORD, DWORD),
             IGOBJ_E("SendQuestEventMessage"))

// 116 0x57E9C0
IGOBJ_STUB_A(BOOL, SendQuestNpcChat, (DWORD_PTR, DWORD_PTR), IGOBJ_E("SendQuestNpcChat"))

// 117 0x57E9F0
IGOBJ_STUB_A(BOOL, SendQuestStartTimeBar, (DWORD, DWORD), IGOBJ_E("SendQuestStartTimeBar"))

// 118 0x57EA20
IGOBJ_STUB_A(BOOL, SendQuestCatchMobResult, (DWORD, DWORD), IGOBJ_E("SendQuestCatchMobResult"))

IGOBJ_STUB_Z(int, IsCatchMob, (DWORD_PTR), IGOBJ_E("IsCatchMob"))  // 119 0x57EA50

// 120 0x57EA80
IGOBJ_STUB_Z(int, DeleteMobForCatchQuest, (DWORD_PTR, DWORD_PTR), IGOBJ_E("DeleteMobForCatchQuest"))

// 121 0x57EAB0
IGOBJ_STUB_Z(int, SpawnCatchCOSForCatchQuest, (DWORD_PTR, DWORD),
             IGOBJ_E("SpawnCatchCOSForCatchQuest"))

IGOBJ_STUB_Z(int, SearchHaveCatchMob, (DWORD), IGOBJ_E("SearchHaveCatchMob"))        // 122 0x57EAE0

IGOBJ_STUB_A(BOOL, DeleteCatchCOS, (DWORD), IGOBJ_E("DeleteCatchCOS"))               // 123 0x57EB10

IGOBJ_STUB_A(BYTE, SetLifeState, (BYTE, BYTE, float), IGOBJ_E("SetLifeState"))       // 124 0x57EB40

IGOBJ_STUB_V(SetChangeObjActiveState, (), IGOBJ_E("SetChangeObjActiveState"))        // 125 0x57EB70

IGOBJ_STUB_A(BOOL, SetInsDungeonInfo, (DWORD, DWORD), IGOBJ_E("SetInsDungeonInfo"))  // 126 0x57EBA0

IGOBJ_STUB_Z(int, GetInsDungeonInfo, (DWORD), IGOBJ_E("GetInsDungeonInfo"))          // 127 0x57EBD0

// 128 0x57F5F0
IGOBJ_STUB_A(BOOL, SetEventResultInfo, (DWORD, DWORD, DWORD), IGOBJ_E("SetEventResultInfo"))

// 129 0x57F620
IGOBJ_STUB_Z(BYTE, GetEventResultInfo, (DWORD, DWORD), IGOBJ_E("GetEventResultInfo"))

IGOBJ_STUB_Z(int, Zoe, (DWORD, DWORD, DWORD, DWORD), IGOBJ_E("Zoe"))                 // 130 0x57EC00

// 131 0x57EC60
IGOBJ_STUB_Z(INT_PTR, GetVolatileQuestData, (DWORD), IGOBJ_E("GetVolatileQuestData"))

// 132 0x57EC90
IGOBJ_STUB_Z(INT_PTR, GetVolatileEventData, (DWORD), IGOBJ_E("GetVolatileEventData"))

// 133 0x57ED50
IGOBJ_STUB_Z(INT_PTR, RegisterSpot_Object, (DWORD, DWORD, DWORD, DWORD, DWORD),
             IGOBJ_E("RegisterSpot_Object"))

// 134 0x57ED80
IGOBJ_STUB_Z(INT_PTR, RegisterSpot_Position, (DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD),
             IGOBJ_E("RegisterSpot_Position"))

IGOBJ_STUB_A(BOOL, UnregisterSpot, (DWORD), IGOBJ_E("UnregisterSpot"))               // 135 0x57EDB0

// 136 0x57EDE0
IGOBJ_STUB_A(BOOL, UnregisterSpotByQuest, (DWORD), IGOBJ_E("UnregisterSpotByQuest"))

// 137 0x57EE10
IGOBJ_STUB_Z(int, InquireSameItem, (DWORD, DWORD_PTR, DWORD, DWORD, DWORD),
             IGOBJ_E("InquireSameItem"))

// 138 0x57EE40
IGOBJ_STUB_Z(BYTE, FindEmptySlotNum, (DWORD, DWORD_PTR), IGOBJ_E("FindEmptySlotNum"))

// 139 0x57EE70
IGOBJ_STUB_Z(INT_PTR, AddItem_EXT,
             (int, const char*, int, DWORD*, int, int, int, int, INT_PTR, int, int,
             INT_PTR), IGOBJ_E("AddItem_EXT"))

// 140 0x57EEA0
IGOBJ_STUB_Z(INT_PTR, DelItem_EXT, (DWORD, DWORD, DWORD, DWORD_PTR, DWORD, DWORD),
             IGOBJ_E("DelItem_EXT"))

IGOBJ_STUB_Z(int, MutateItemAt, (DWORD, DWORD_PTR), IGOBJ_E("MutateItemAt"))  // 141 0x57EED0

IGOBJ_STUB_Z(int, CompareMyAndGuildMaster, (), IGOBJ_E("CompareMyAndGuildMaster"))   // 142 0x57EC30

// 143 0x57EF30
IGOBJ_STUB_A(BOOL, QB_ForceBlockOperation, (DWORD), IGOBJ_E("QB_ForceBlockOperation"))

IGOBJ_STUB_A(BOOL, QB_ReleaseBlockedJob, (DWORD), IGOBJ_E("QB_ReleaseBlockedJob"))   // 144 0x57EF60

IGOBJ_STUB_Z(int, QB_IsBlocked, (DWORD), IGOBJ_E("QB_IsBlocked"))                    // 145 0x57EF90

IGOBJ_STUB_Z(BYTE, GetCurArmorType, (DWORD_PTR), IGOBJ_E("GetCurArmorType"))  // 146 0x57EF00

IGOBJ_STUB_Z(BYTE, GetGender, (), IGOBJ_E("GetGender"))                              // 147 0x57EFC0

IGOBJ_STUB_V(AddDisplayEffect, (const char*, ...), IGOBJ_E("AddDisplayEffect"))      // 148 0x57EFF0

// 149 0x57F020
IGOBJ_STUB_Z(int, ForceDropItem,
             (DWORD_PTR, DWORD, DWORD, DWORD_PTR, DWORD, DWORD, DWORD, DWORD_PTR),
             IGOBJ_E("ForceDropItem"))

// 151 0x57D5A0
IGOBJ_STUB_V(SetWorldLayerData, (const char*, const __int64*), IGOBJ_E("SetWorldLayerData"))

// 153 0x57D6A0
IGOBJ_STUB_V(SaveCurPosAsLastTelPosition, (), IGOBJ_E("SaveCurPosAsLastTelPosition"))

// 154 0x57F050
IGOBJ_STUB_A(BOOL, GetEquipedWeaponType, (DWORD_PTR, DWORD_PTR), IGOBJ_E("GetEquipedWeaponType"))

IGOBJ_STUB_V(RefreshEventGuideData, (), IGOBJ_E("RefreshEventGuideData"))            // 155 0x57F080

// 156 0x57F0B0
IGOBJ_STUB_A(BOOL, SetAvailableInteractionPerGObj, (DWORD),
             IGOBJ_E("SetAvailableInteractionPerGObj"))

IGOBJ_STUB_A(BOOL, BackupData, (int, int), IGOBJ_E("BackupData"))                    // 157 0x57F0E0

IGOBJ_STUB_Z(CMsg*, AllocMsgForPeer, (WORD), IGOBJ_E("AllocMsgForPeer"))             // 158 0x57F110

IGOBJ_STUB_A(BOOL, SendMsgToPeer, (CMsg*), IGOBJ_E("SendMsgToPeer"))                 // 159 0x57F140

IGOBJ_STUB_A(INT_PTR, SetTalkMenuTitle, (DWORD_PTR), IGOBJ_E("SetTalkMenuTitle"))  // 160 0x57F170

// 161 0x57F1D0
IGOBJ_STUB_A(BOOL, RegisterTalkMenuItem, (DWORD_PTR, DWORD_PTR, DWORD),
             IGOBJ_E("RegisterTalkMenuItem"))

IGOBJ_STUB_Z(int, IsFirstTalkMenuEnable, (), IGOBJ_E("IsFirstTalkMenuEnable"))       // 162 0x57F260

IGOBJ_STUB_V(ShowFirstTalkMenu, (), IGOBJ_E("ShowFirstTalkMenu"))                    // 163 0x57F200

// 164 0x57F230
IGOBJ_STUB_A(BOOL, EnableTalkMenuItem, (DWORD_PTR, DWORD), IGOBJ_E("EnableTalkMenuItem"))

IGOBJ_STUB_V(ResetQuestBlock, (), IGOBJ_E("ResetQuestBlock"))                        // 165 0x57F2C0

// 166 0x57F2F0
IGOBJ_STUB_Z(int, RegisterNPCInteractionBlock, (DWORD_PTR, DWORD),
             IGOBJ_E("RegisterNPCInteractionBlock"))

// 167 0x57F320
IGOBJ_STUB_Z(int, UnregisterNPCInteractionBlock, (DWORD_PTR, DWORD),
             IGOBJ_E("UnregisterNPCInteractionBlock"))

IGOBJ_STUB_Z(int, IsInteractionAble, (DWORD_PTR), IGOBJ_E("IsInteractionAble"))  // 168 0x57F350

IGOBJ_STUB_A(BOOL, ChattingByProxy, (DWORD_PTR), IGOBJ_E("ChattingByProxy"))  // 169 0x57F3B0

// 170 0x57F3E0
IGOBJ_STUB_A(BOOL, ChattingByProxyArg, (DWORD_PTR, DWORD_PTR), IGOBJ_E("ChattingByProxyArg"))

IGOBJ_STUB_A(BOOL, SetCharacterState, (DWORD, DWORD), IGOBJ_E("SetCharacterState"))  // 171 0x57F410

// 172 0x57F440
IGOBJ_STUB_Z(BOOL, EnterWorld, (DWORD, GOBJ_PLACE, GOBJ_PLACE, float, DWORD), IGOBJ_E("EnterWorld"))

IGOBJ_STUB_Z(WORD, ExpandInventory, (DWORD, DWORD), IGOBJ_E("ExpandInventory"))      // 173 0x57F470

IGOBJ_STUB_Z(WORD, ExpandInventory2, (DWORD), IGOBJ_E("ExpandInventory"))            // 174 0x57F4A0

// 175 0x57F4D0
IGOBJ_STUB_Z(int, IsUsingBunusTimeOfGoldTimeItem, (), IGOBJ_E("IsUsingBunusTimeOfGoldTimeItem"))

IGOBJ_STUB_Z(int, IsPremiumItemPlayState, (), IGOBJ_E("IsPremiumItemPlayState"))     // 176 0x57F500

// 177 0x57F530
IGOBJ_STUB_Z(int, IsQuestByCompositeItem, (DWORD), IGOBJ_E("IsQuestByCompositeItem"))

// 178 0x57F560
IGOBJ_STUB_Z(int, UseQuestByCompositeItem, (DWORD), IGOBJ_E("UseQuestByCompositeItem"))

// 179 0x57F590
IGOBJ_STUB_Z(BYTE, GetRemainCountOfQuestByCompositeItem, (DWORD),
             IGOBJ_E("GetRemainCountOfQuestByCompositeItem"))

// 180 0x57F5C0
IGOBJ_STUB_Z(BYTE, GetMaxCountOfQuestByCompositeItem, (DWORD),
             IGOBJ_E("GetMaxCountOfQuestByCompositeItem"))

IGOBJ_STUB_Z(CEventHandlers*, GetEventHandlers, (), IGOBJ_E("GetEventHandlers"))     // 181 0x57F650

// 182 0x57F710
IGOBJ_STUB_Z(CEventHandlers*, GetWorldLayerEventHandlers, (), IGOBJ_E("GetWorldLayerEventHandlers"))

IGOBJ_STUB_A(WORD, LeaveWorldReq, (), IGOBJ_E("LeaveWorldReq"))                      // 183 0x57F680

// 184 0x57D6D0
IGOBJ_STUB_Z(int, REH_OnTrapped, (DWORD, DWORD_PTR, DWORD_PTR), IGOBJ_E("REH_OnTrapped"))

IGOBJ_STUB_Z(INT_PTR, GetCurSelectedObj, (), IGOBJ_E("GetCurSelectedObj"))  // 185 0x57D540

IGOBJ_STUB_Z(int, IHaveTradeItem, (), IGOBJ_E("IHaveTradeItem"))                     // 186 0x57F6B0

IGOBJ_STUB_Z(int, IHaveCart, (), IGOBJ_E("IHaveCart"))                               // 187 0x57F6E0

// 188 0x57F710 (the body of slot 182)
IGOBJ_STUB_Z(int, GetWorldLayerEventHandlers2, (), IGOBJ_E("GetWorldLayerEventHandlers"))

IGOBJ_STUB_Z(int, IHaveMercenary, (), IGOBJ_E("IHaveMercenary"))                     // 189 0x57F740

IGOBJ_STUB_A(BOOL, BanToDefaultWorld, (DWORD), IGOBJ_E("BanToDefaultWorld"))         // 190 0x57F770

IGOBJ_STUB_A(BOOL, ActivateAI, (DWORD), IGOBJ_E("ActivateAI"))                       // 191 0x57F7A0

IGOBJ_STUB_Z(BYTE, GetMonsterType, (), IGOBJ_E("GetMonsterType"))                    // 192 0x57F800

IGOBJ_STUB_Z(int, IsPartySupportMonster, (), IGOBJ_E("IsPartySupportMonster"))       // 193 0x57F830

IGOBJ_STUB_A(BOOL, ConsumeHpMp, (DWORD, DWORD, DWORD), IGOBJ_E("ConsumeHpMp"))       // 194 0x57F860

IGOBJ_STUB_Z(int, IsChinsTombMonster, (), IGOBJ_E("IsChinsTombMonster"))             // 195 0x57F890

IGOBJ_STUB_Z(int, EnterScriptMode, (DWORD_PTR, DWORD), IGOBJ_E("EnterScriptMode"))  // 196 0x57F8C0

// 197 0x57F8F0
IGOBJ_STUB_A(BOOL, UpdateHwanLevel, (DWORD), "## Illegal ##  IGObj::UpdateHwanLevel TypeID: %u")

// 198 0x57F920
IGOBJ_STUB_A(BOOL, SetBodyMode, (BYTE, BYTE, float, DWORD),
             "## Illegal ##  IGObj::SetBodyMode TypeID: %u")

// 199 0x57F950
IGOBJ_STUB_Z(int, CountEmptyInventory, (DWORD, DWORD_PTR, DWORD, DWORD),
             "## Illegal ##  IGObj::CountEmptyInventory TypeID: %u")

// 200 0x57F980
IGOBJ_STUB_A(BOOL, EngageBuffSkill, (DWORD_PTR, DWORD_PTR),
             "# Illegal ## IGOBJ::EngageBuffSkill TypeID: %u")

// 201 0x57F9B0
IGOBJ_STUB_Z(int, PostTempleReputationSetReq, (std::string, DWORD),
             "# Illegal ## IGOBJ::PostTempleReputationSetReq TypeID: %u")

// 202 0x57FA40
IGOBJ_STUB_Z(int, PostTempleReputationCheckReq, (std::string),
             "# Illegal ## IGOBJ::PostTempleReputationCheckReq TypeID: %u")

// 203 0x57FAD0
IGOBJ_STUB_V(NotifyClientAPIconStatus, (),
             "# Illegal ## IGOBJ::NotifyClientAPIconStatus TypeID: %u")

// 204 0x57FB00
IGOBJ_STUB_Z(int, IsActiveBuff, (DWORD_PTR), "# Illegal ## IGOBJ::IsActiveBuff TypeID: %u")

// 205 0x57FB30
IGOBJ_STUB_Z(int, GetRemainSkillPoint, (), "# Illegal ## IGOBJ::GetRemainSkillPoint TypeID: %u")

// 206 0x57FB60
IGOBJ_STUB_Z(int, ShowRewardWindow, (DWORD, DWORD, DWORD_PTR, DWORD_PTR),
             IGOBJ_E("ShowRewardWindow"))

// 207 0x57FBC0
IGOBJ_STUB_Z(int, IsAccomplishedCollectionBook_Theme, (DWORD),
             "## Illegal ##  IGObj::IsAccomplishedCollectionBook_Theme(DWORD) TypeID: %u")

// 208 0x57FB90
IGOBJ_STUB_Z(int, IsAccomplishedCollectionBook_Theme2, (DWORD_PTR),
             "## Illegal ##  IGObj::IsAccomplishedCollectionBook_Theme(LPCTSTR) TypeID: %u")

// 209 0x57FC20
IGOBJ_STUB_Z(int, IsRegisteredCollectionBook_Item, (DWORD, DWORD),
             "## Illegal ##  IGObj::IsRegisteredCollectionBook_Item(DWORD) TypeID: %u")

// 210 0x57FBF0
IGOBJ_STUB_Z(int, IsRegisteredCollectionBook_Item2, (DWORD_PTR),
             "## Illegal ##  IGObj::IsRegisteredCollectionBook_Item(LPCTSTR) TypeID: %u")

// ---------------------------------------------------------------------------------------------
// The objects (0xCE25DC / 0xCE25EC / 0xCE25FC have no initializer in the original: zero-filled
// and never destroyed; here they are ordinary vectors).

std::vector<CQuestBase*> g_vecAutoQuest;

std::vector<CQuestBase*> g_vecEventObject;

std::vector<DWORD> g_vecGlobalEventID;


// ---------------------------------------------------------------------------------------------
// Quest::CQuestManager

// The singleton step runs first (assert, g_pQuestManager); +0x3C stays as it is (zero).
Quest::CQuestManager::CQuestManager()
{
}

Quest::CQuestManager::~CQuestManager()
{
}
