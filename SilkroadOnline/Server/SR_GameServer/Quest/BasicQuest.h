#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "SR_GameServer/EventHandlers.h"           // CEventHandlerLinks
#include "SR_GameServer/QuestManager.h"            // CQuestScriptHost
#include "SR_GameServer/Quest/QuestBase.h"

class CGObjChar;
class CMissionBase;
class IGObj;
struct GOBJ_PLACE;
struct sQuestReward;
struct sQuestMissionHead;
struct sQuestMission1;
namespace Quest { class CGameServer; }

// BasicQuest.h: CBasicQuest (vftable 0xB3EC04, 103 slots), the quest object of the quest scripts
// (the quests of the vector 0xD67510, the CQEV_ALL_BASIC_* quests, the CQ* quests with a C++
// class of their own; CQuestAType 0xB2A914 has the same slots). Its script (sub_8706B0's
// bindings LuaSetStartCodition, LuaSetMissionData, ...) fills the members; the quest manager
// raises the game events into RaiseEvent (slot 2), which dispatches them to the handler slots
// 21 .. 54.

// The 4-byte value +0x570 (WORD value, WORD set flag).
struct BASIC_QUEST_570
{
    WORD    wValue;         // +0
    WORD    wSet;           // +2
};

// The start conditions of a quest (0x48 bytes at +0x308, new'd by slots 17 / 19; packed: the
// DWORD +0x23). sub_91B950 (__stdcall) is the constructor, sub_91F730 the destructor (both
// vectors freed; slot 82). The script sets them (LuaSetStartCodition, chunk 42).
#pragma pack(push, 1)
struct sQuestCondition
{
    // sub_91B950 (__stdcall): the members below zero, m_byCountry 3; the vectors' allocator
    // DWORDs (+0x28 / +0x38) are not touched.
    sQuestCondition();
    // The destructor (sub_91F730 (__stdcall): both vectors destroyed; slot 82) is the
    // compiler's.

    // The flags: 0x1 minimum level, 0x2 the quest lists (+0x408 ..), 0x4 the item lists,
    // 0x8 m_nTimeLimit required, 0x100 the country, 0x200 the gender, 0x1000 the job,
    // 0x20000 day / night (m_nTimeKind), 0x100000 a real-time quest (local time, daily count).
    DWORD                       m_dwFlags;          // +00
    int                         m_nMinLevel;        // +04
    int                         m_nTimeKind;        // +08 1: only at night (20 .. 3 h), 2: only by day
    int                         m_nRepeatMax;       // +0C the starts per timer period (timer 5 s)
    int                         m_nRepeatLeft;      // +10
    int                         m_nLastHour;        // +14 the hour slot 21 saw last
    int                         m_nTimeLimit;       // +18 seconds (event 14 counts down)
    BYTE                        m_byTimerKind;      // +1C 1 / 4: event 14, 2: event 24
    BYTE                        m_by1D;             // +1D 1: the accept text 318 when counted
    BYTE                        m_byGender;         // +1E
    BYTE                        m_byCountAchievement; // +1F 1: the drop counts an achievement
    BYTE                        m_byJob;            // +20
    BYTE                        m_bJobEqual;        // +21 1: the job must be m_byJob, 0: not
    BYTE                        m_byResetBlock;     // +22 1: event 5 resets the quest block
    DWORD                       m_dwPartyLevel;     // +23 the level a party member needs (slot 70)
    BYTE                        m_byCountry;        // +27 3: every country
    std::vector<std::string>    m_vecAllItem;       // +28 every item is needed (flag 0x4)
    std::vector<std::string>    m_vecAnyItem;       // +38 one of the items is needed (flag 0x4)
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(sQuestCondition, m_byCountry) == 0x27);
C_ASSERT(FIELD_OFFSET(sQuestCondition, m_vecAllItem) == 0x28);
C_ASSERT(sizeof(sQuestCondition) == 0x48);

// The NPCs of a quest (0x28 bytes at +0x310 and +0x3BC, new'd by slots 17 / 19 with the first
// two DWORDs zero). The script sets them (chunk 42).
struct sQuestNPCList
{
    DWORD           m_dwFlags;          // +00 bit 0: the NPCs are set up (slots 70 / 72 / 74)
    int             m_nCount;           // +04 at most 8
    const char*     m_apszNPC[8];       // +08 the code names
};

C_ASSERT(sizeof(sQuestNPCList) == 0x28);

// The catch-monster target of a quest (0x0A bytes at +0x568, new'd zero by slots 17 / 19; set by
// slot 91).
#pragma pack(push, 1)
struct sQuestCatchMonster
{
    DWORD           m_dwRefObjID;       // +00
    DWORD           m_dwAI;             // +04 Quest::CGameServer::GetAIOfCodeName
    BYTE            m_byLevel;          // +08 the Lvl of the monster's object row
    BYTE            m_byArg;            // +09 slot 91's second argument
};
#pragma pack(pop)

C_ASSERT(sizeof(sQuestCatchMonster) == 0x0A);

// The quest data of a player (IGObj::GetQuestData) the CBasicQuest slots use.
struct sBasicQuestData
{
    BYTE    m_bStarted;             // +0 1 once the quest started for the player
    BYTE    m_byPayStep;            // +1 1: the missions are done; 2 .. 8: the reward steps of
                                    //    slot 67; 8: paid
    BYTE    m_byMissionMask;        // +2 a bit per mission (the mission's BYTE +8)
    BYTE    m_byRewardKey;          // +3 the key of the reward (m_mapReward), a bit per choice
    BYTE    m_byRemainTime;         // +4 the seconds left (m_nTimeLimit)
    BYTE    m_by05;                 // +5 the monster index of the last gathered item (C124m)
    WORD    m_w06;                  // +6 kill counter 0 of the kill missions (C124m: was
                                    //    m_ab05[3] with +5)
    BYTE    m_by08;                 // +8 1 -> 2 when the quest is completed (slot 69)
    BYTE    m_by09;                 // +9
    WORD    m_w0A;                  // +A 1: the dialog item was picked up (CQTUTORIAL2_CH_3);
                                    //    kill counter 1 of the kill missions
    WORD    m_w0C;                  // +C (QT2) cleared by the drop slots of template Q012;
                                    //    kill counter 2 of the kill missions
};

// The volatile quest data of a player (IGObj::GetVolatileQuestData): the player event handlers
// of the quest, one DWORD per event (RegisterEventHandler(1, quest ID, event)). The first five
// are the ones of sQuestPlayerHandlers (QuestScriptUtil.h).
struct sBasicQuestHandlers
{
    DWORD_PTR m_dwEvent04;            // +00
    DWORD_PTR m_dwEvent09;            // +04
    DWORD_PTR m_dwEvent14;            // +08 or event 24 (sQuestCondition::m_byTimerKind 2)
    DWORD_PTR m_dwEvent15;            // +0C
    DWORD_PTR m_dwEvent21;            // +10
    DWORD_PTR m_dwEvent17;            // +14
    DWORD   m_dw18;                 // +18
    DWORD_PTR m_dwEvent25;            // +1C
    DWORD_PTR m_dwEvent26;            // +20
    DWORD_PTR m_dwEvent27;            // +24
    DWORD   m_dw28;                 // +28
    DWORD_PTR m_dwEvent29;            // +2C
    DWORD_PTR m_dwEvent30;            // +30
    DWORD_PTR m_dwEvent32;            // +34
    DWORD_PTR m_dwEvent33;            // +38
    DWORD_PTR m_dwEvent59;            // +3C
    DWORD_PTR m_dwEvent38;            // +40 (C125) the event 38 handler of the CQTUTORIAL2_CH_1 /
                                    //    EU_1 quests
    DWORD_PTR m_dwEvent39;            // +44 (C125: m_adw40[3] split) the event 39 handler of the
                                    //    CQTUTORIAL2_CH_2 / EU_2 quests (the potion used)
    DWORD_PTR m_dwEvent40;            // +48 (C125: was m_dw48) the event 40 handler of the
                                    //    CQTUTORIAL2_CH_6 / EU_6 quests (the armour worn)
    DWORD_PTR m_dwEvent12;            // +4C (the CQTUTORIAL2_* quests)
    DWORD_PTR m_dwEvent53;            // +50
    DWORD_PTR m_dw54;                 // +54
    DWORD_PTR m_dwEvent61;            // +58
};

C_ASSERT(FIELD_OFFSET(sBasicQuestHandlers, m_dwEvent12) == 0x4C);
C_ASSERT(FIELD_OFFSET(sBasicQuestHandlers, m_dwEvent61) == 0x58);

// The mission kinds of the quest missions (sQuestMissionHead::m_dw09; m_vecMission, built by
// sub_929660, chunk 73). The kind picks the mission handler of m_vecMissionHandler.
enum
{
    QUEST_MISSION_GATHER_FROM_MONSTER   = 1,
    QUEST_MISSION_KILL_MONSTER          = 2,
    QUEST_MISSION_DELIVER_ITEM          = 3,
    QUEST_MISSION_GATHER_FROM_NPC       = 4,
    QUEST_MISSION_5                     = 5,
    QUEST_MISSION_DIALOG                = 6,
    QUEST_MISSION_CATCH_MONSTER         = 8,
    QUEST_MISSION_DIFFERENT_QUEST_CLEAR = 9,
    QUEST_MISSION_CHANGE_ITEM           = 10,
    QUEST_MISSION_TIME_CHECK            = 11,
    QUEST_MISSION_KILL_PLAYER           = 12,
    QUEST_MISSION_TALISMAN              = 13
};

// The script functions of a quest (m_apszScriptFunc; the script names them, chunk 42).
enum
{
    QUEST_SCRIPT_TALK       = 0,    // event 1 (count > 0)
    QUEST_SCRIPT_DROP       = 1,    // slot 63, event 26 (count > 1)
    QUEST_SCRIPT_CLOSE      = 2,    // slot 62 (count > 1)
    QUEST_SCRIPT_RESUME     = 3,    // slot 58 (count > 1)
    QUEST_SCRIPT_START      = 4,    // slot 61 (count > 1), event 14 (count > 3)
    QUEST_SCRIPT_EVENT54    = 5     // event 54 (count > 1)
};

// CBasicQuest (vftable 0xB3EC04, 103 slots; ctor 0x91E200 chunk 122, dtor 0x91E4F0 chunk 105).
// Slots 0, 1, 5 .. 12, 16 and 18 are the CQuestBase ones; 28, 35, 37 .. 39, 41, 42, 44, 45,
// 49 .. 52 are nullsub_6 (eax not set; 0 here); 47 / 48 are the body of 46; 73 the one of 72.
// Size: at least 0x574 (the constructor's last member); no allocation of it is known.
class CBasicQuest : public CQuestBase
{
public:
    typedef std::map<DWORD, std::vector<DWORD>*>    ValueListMap;
    typedef std::map<BYTE, sQuestReward*>           RewardMap;

    // CBasicQuest::ctor (0x91E200, chunk 122; the code name in edx, the object pushed).
    explicit CBasicQuest(const char* pszCodeName);

    // 2 (vf02 0x91F840): the event to its handler slot (the events 1 .. 61, see the body); an
    // unknown event is asserted and traced. The binary returns nothing (eax is the slot's).
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer);
    // 3 (vf03 0x9222D0): an accepted quest in progress resumes (slot 58).
    virtual INT_PTR OnAccepted(CGObjPC* pPC);
    // 4 (vf04 0x91F280): "Quest Uninitialize": the NPC handlers unregistered, then slot 82.
    virtual int Slot04();
    // 13 (vf13 0x927A60): the script file ./Script/VIETNAM/<name> of the quest ID run again.
    virtual void OnScriptReset13(DWORD dwID, const char* pszCodeName);
    // 14 (vf14 0x927B70): the missions of the code name built again (sub_929660).
    virtual void OnScriptReset14(DWORD dwID, const char* pszCodeName);
    // 15 (vf15 0x927B90): every quest script file loaded again (QuestScript_LoadFiles; jmp, its
    // eax is dropped here).
    virtual void Slot15();
    // 17 (vf17 0x91E7F0): "Initialize": the quest ID, the condition / NPC / catch blocks,
    // SetupConfig, the mission handlers by mission kind (the code names checked), the reward
    // flags, the NPCs, the repeat timer. TRUE when ready.
    virtual int Slot17();
    // 19 (vf19 0x927BA0): slot 17 with the missions built from the code name (sub_929660)
    // instead of SetupConfig.
    virtual int Slot19();
    // 20 (scalar deleting 0x91E430): ~CBasicQuest (0x91E4F0, chunk 105).
    virtual ~CBasicQuest();

    // 21 .. 54: the event handlers (RaiseEvent's arguments: the first object, the event, the
    // kind, the second object; which one is the player depends on the event).
    virtual int OnEvent02(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 21 vf21
    virtual INT_PTR OnEvent01(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 22 vf22
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 23 vf23
    virtual INT_PTR OnEvent04(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 24 vf24
    virtual INT_PTR OnEvent53(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 25 vf25
    virtual INT_PTR OnEvent06(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 26 vf26
    virtual INT_PTR OnEvent09(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 27 vf27
    virtual int OnEvent07(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 28
    {
        return 0;
    }
    virtual INT_PTR OnEvent08(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 29 vf29
    virtual INT_PTR OnEvent10(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 30 vf30
    virtual int OnEvent11(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 31 vf31
    virtual INT_PTR OnEvent14(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 32 vf32
    virtual INT_PTR OnEvent15(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 33 vf33
    virtual int OnEvent21(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 34 vf34
    virtual int OnEvent17(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 35
    {
        return 0;
    }
    virtual int OnEvent20(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 36 vf36
    virtual int OnEvent23(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 37
    {
        return 0;
    }
    virtual int OnEvent24(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 38
    {
        return 0;
    }
    virtual int OnEvent25(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 39
    {
        return 0;
    }
    virtual int OnEvent54(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 40 vf40
    virtual INT_PTR OnEvent29(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 41
    {
        return 0;
    }
    virtual INT_PTR OnEvent30(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 42
    {
        return 0;
    }
    virtual INT_PTR OnEvent26(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 43 vf43
    virtual int OnEvent27(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 44
    {
        return 0;
    }
    virtual int OnEvent28(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 45
    {
        return 0;
    }
    // 46 / 47 / 48 (vf46 0x921FD0, one body): the events 32, 33 and 59.
    virtual int OnEvent32(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 46 vf46
    virtual int OnEvent33(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 47 vf46
    {
        return OnEvent32(pObj, nEvent, nKind, pOther);
    }
    virtual int OnEvent59(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 48 vf46
    {
        return OnEvent32(pObj, nEvent, nKind, pOther);
    }
    virtual INT_PTR OnEvent38(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 49
    {
        return 0;
    }
    virtual INT_PTR OnEvent39(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 50
    {
        return 0;
    }
    virtual INT_PTR OnEvent40(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 51
    {
        return 0;
    }
    virtual INT_PTR OnEvent12(IGObj* pObj, int nEvent, int nKind, IGObj* pOther)   // 52
    {
        return 0;
    }
    virtual INT_PTR OnEvent60(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 53 vf53
    virtual INT_PTR OnEvent61(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);  // 54 vf54

    // 55 (pure): the quest's set-up (missions, reward, NPCs) from its own class.
    virtual int SetupConfig() = 0;                                          // 55
    // 56 (ReturnConst_1_3: mov eax, 1 / ret).
    virtual int Slot56()
    {
        return 1;
    }
    // 57 (vf57 0x91F7D0): m_byRewardKey from the reward's index list. Returns the quest.
    virtual INT_PTR SetRewardKey(const sQuestReward* pReward);                 // 57
    // 58 (vf58 0x922800): the quest resumes for the player (script, handlers, spots).
    virtual int ResumeQuest(IGObj* pPlayer);                                // 58
    // 59 (vf59 0x922CF0): the player's reward key has a reward.
    virtual int HasReward(IGObj* pPlayer);                                  // 59
    // 60 (vf60 0x922D60): the reward of the player's reward key.
    virtual sQuestReward* GetReward(IGObj* pPlayer);                        // 60
    // 61 (vf61 0x922DE0): the quest starts for the player (status 1, handlers, log 200).
    virtual int StartQuest(IGObj* pPlayer);                                 // 61
    // 62 (vf62 0x9235C0): the quest is closed for the player (handlers off, log 201).
    virtual int CloseQuest(IGObj* pPlayer);                                 // 62
    // 63 (vf63 0x923930): the quest is dropped (items taken, status 6, log 202).
    virtual INT_PTR DropQuest(IGObj* pPlayer, int nArg);                        // 63
    // 64 (nullsub_4, ret 4).
    virtual void Slot64(DWORD dwArg)
    {
    }
    // 65 (vf65 0x924250, "CBasicQuest::PayQuest"): the mission items taken (gold / exp per
    // item), then the reward (slot 67) and the close.
    virtual int PayQuest(IGObj* pPlayer, IGObj* pNPC, int nArg);           // 65
    // 66 (vf66 0x925130): the player has room for the reward and can give the mission items.
    virtual int CanPayQuest(IGObj* pPlayer);                                // 66
    // 67 (vf67 0x924CF0): the reward (items, exp, gold, inventory, skill points, reputation,
    // Hwan level; log 204).
    virtual int GiveReward(IGObj* pPlayer, IGObj* pNPC);                   // 67
    // 68 (vf68 0x9250A0): the reward items of the collection books noticed (the AP icon).
    virtual void RefreshAPIcon(IGObj* pPlayer);                             // 68
    // 69 (vf69 0x9259C0): the missions checked; the contents and the completed status.
    virtual int CheckComplete(IGObj* pPlayer, int nArg, int bNoMission, const char* pszCodeName,
                              INT_PTR nArg5);                                   // 69
    // 70 (vf70 0x925D20): the spots (quest marks) of the NPCs for the player.
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC);                  // 70
    // sub_87F5D0 (C125; QTUTORIAL2_CH_3.cpp): slot 70 of CQTUTORIAL2_CH_2 / CH_3 / EU_2 / EU_3
    // (one body, identical code folding): UpdateSpots with the in-progress marks only at the
    // first NPC (2) and the second one (3 with a reward, else 2).
    INT_PTR UpdateTutorialSpots(IGObj* pPlayer, IGObj* pNPC);
    // sub_8F4770 (C135; QNO_CH_HWAN_1_4.cpp): slot 70 of CQNO_CH_HWAN_1_3 / 1_3_1 / 1_4_1 and the
    // EU ones (one body, identical code folding): UpdateSpots whose in-progress mark of a quest
    // with several NPCs goes to the second NPC (3) with a reward, else to the first one (2).
    INT_PTR UpdateHwanSpots(IGObj* pPlayer, IGObj* pNPC);
    // sub_9108B0 (C136; QNO_RM_ARCHEMY_8.cpp): slot 63 of CQNO_RM_MEETROC_ECT_1 .. 3 and
    // CQNO_RM_ARCHEMY_1 .. 8 (one body, identical code folding): DropQuest without the script and
    // the item removal: the timer, event 17 and gather handlers unregistered, the achievement,
    // status 6, saved, logged 202, the quest block reset.
    int DropGatherQuest(IGObj* pPlayer, int nArg);
    // 71 (vf71 0x9262A0): the player may start the quest (the start conditions).
    virtual int CanStart(IGObj* pPlayer, IGObj* pNPC, int bTimerFree);     // 71
    // C137: the slot 71 of CQTUTORIAL2_EU_1 (0x882C10) and CQTUTORIAL2_EU_7 (0x888640; the same
    // code, one more quest giver): a talk at an NPC other than the first nGivers (more than
    // one NPC) fails, then CBasicQuest::CanStart's checks without the daily reset
    // (QTUTORIAL2_EU_1.cpp).
    int CanStartTutorial2(IGObj* pPlayer, IGObj* pNPC, int bTimerFree, int nGivers);
    // 72 / 73 (vf72 0x926ED0): the NPCs of m_pNPCList found, their handlers and talk menu. 1.
    virtual int SetupNPCs();                                                // 72
    virtual int SetupNPCs73()                                               // 73 vf72
    {
        return SetupNPCs();
    }
    // 74 (vf74 0x927040): the same for m_pNPCList2 (without the registration of slot 79). 1.
    // The slot takes one stack argument (retn 4) that it does not read.
    virtual int SetupNPCs2(DWORD dwUnused);                                 // 74
    // 75 (vf75 0x9271A0, "CBasicQuest::SetupMissionNPC"): the IDs of m_vecMissionNPC sent.
    virtual INT_PTR SendMissionNpcIDs(IGObj* pPlayer);                          // 75
    // 76 (vf76 0x9272F0): the IDs of m_vecNPC2 sent.
    virtual INT_PTR SendNpcIDs2(IGObj* pPlayer);                                // 76
    // 77 (nullsub_2, ret 8).
    virtual void Slot77(DWORD dwArg1, DWORD dwArg2)
    {
    }
    // 78 (vf78 0x922450): the quest ID registered at the monster of the mission.
    virtual int RegisterAtMob(int nMission, int nIndex);                    // 78
    // 79 (vf79 0x926B20, the folded CQuestBase::RegisterAtRefObj).
    virtual int RegisterAtNPC(const char* pszCodeName)                      // 79
    {
        return RegisterAtRefObj(pszCodeName);
    }
    // 80 / 81 (vf80 0x926E70 / vf81 0x926EA0): the quest ID inserted into the set 0xD267F4
    // (the quests with a kill-player mission) / 0xD26D74 (the quests with a reputation reward);
    // TRUE when it was new.
    virtual BOOL AddToKillPlayerSet();                                      // 80
    virtual BOOL AddToReputationSet();                                      // 81
    // 82 (vf82 0x91F330): the script data freed and emptied.
    virtual void Clear();                                                   // 82
    // 83 (vf83 0x9208D0): the deliver / gather items of the missions given to the player.
    virtual BYTE GiveMissionItems(IGObj* pPlayer, IGObj* pNPC, BYTE byKinds); // 83
    // 84 (vf84 0x920E60): the mission kinds as bits (1: 3, 2: 4, 4: 6, 8: 8).
    virtual BYTE GetMissionKinds(IGObj* pPlayer);                           // 84
    // 85 (vf85 0x91FC50): the talk of a mission NPC (deliver / dialog missions).
    virtual int OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 85
    // 86 (vf86 0x922340): the place of the object (its position, when its region is known).
    virtual void GetObjPlace(IGObj* pObj, GOBJ_PLACE* pPlace);             // 86
    // 87 (vf87 0x9223C0): IGObj::SendQuestNpcChat.
    virtual int SendNpcChat(IGObj* pObj, DWORD dwArg1, DWORD dwArg2);      // 87
    // 88 (vf88 0x9223E0): the result info of a mission bit.
    virtual void UpdateMissionResult(IGObj* pPlayer, DWORD dwArg, BYTE byBit, int bForce); // 88
    // 89 (vf89 0x926CC0): the quest ID registered at the item object (the map 0xD26274).
    virtual int RegisterAtItem(const char* pszCodeName);                    // 89
    // 90 (vf90 0x9261D0): the party condition of the quest (m_by2E) holds for the player.
    virtual int CheckParty(IGObj* pPlayer);                                 // 90
    // 91 (vf91 0x9273E0): the catch-monster target. TRUE when every value is set.
    virtual int SetCatchMonster(const char* pszCodeName, BYTE byArg);      // 91
    // 92 (vf92 0x927580): a value added to the list of the key (m_mapValueList, once).
    virtual void AddListValue(DWORD dwKey, DWORD dwValue);                  // 92
    // 93 (vf93 0x9277C0): why the player cannot take the quest (0 can, 1 .. 5).
    virtual int GetStartState(IGObj* pPlayer, BYTE byParty);               // 93
    // 94 (vf94 0x9276F0): the player is in a shared party.
    virtual BYTE IsInSharedParty(IGObj* pPlayer);                           // 94
    // 95 (vf95 0x9287C0): the reward of the quest ID from _RefQuestReward(_Items).
    virtual int LoadReward(DWORD dwQuestID, BYTE byIndexCount);             // 95
    // 96 (vf96 0x928E80): the player has a free slot per reward item stack.
    virtual BOOL HasRewardSlots(IGObj* pPlayer, sQuestReward* pReward);     // 96
    // 97 (vf97 0x929220): the group-0 item exchange of a count.
    virtual int ExchangeReward(IGObj* pPlayer, IGObj* pNPC, BYTE byGroup, int nCount); // 97
    // 98 (vf98 0x928FC0): the group-0 exchange of everything the player has.
    virtual int ExchangeAll(IGObj* pPlayer);                                // 98
    // 99 (vf99 0x929460): an item given (IGObj::AddItem_EXT; rented when the code is known).
    virtual int GiveItem(IGObj* pPlayer, const char* pszCodeName, int nCount,
                         const char* pszRentCodeName, int nArg);            // 99
    // 100 (sub_929540, chunk 97; folded with CNormalEvent::TakeItems): the items taken.
    virtual int TakeItems(IGObj* pObj, const char* pszCodeName, int nCount); // 100
    // 101 (vf101 0x9295F0): the reward items' choice marks cleared.
    virtual INT_PTR ClearRewardSelection(IGObj* pPlayer);                       // 101
    // 102 (ReturnConst_0_7: xor eax, eax / ret).
    virtual int Slot102()
    {
        return 0;
    }

    // Obj::SetField_0x56C (quest in eax, value pushed; sub_86A710): BYTE +0x56C. Returns the quest.
    CBasicQuest* Set56C(BYTE byValue);
    // Obj::SetField_0x484 (quest in eax, value in ecx; sub_86A600): +0x484. Returns the quest.
    CBasicQuest* Set484(DWORD dwValue);
    // Obj::GetField_0x48C (quest in eax; sub_86FEB0): DWORD +0x48C.
    DWORD Get48C() const;
    // sub_9286E0 (reward in edi, quest in esi; sub_8703A0): slot 57 with the reward, then the pair
    // (m_byRewardKey, reward) is inserted into m_mapReward (an existing key keeps its reward).
    // eax is the address of a local pair (not usable).
    void AddReward(sQuestReward* pReward);
    // sub_928720 (quest in ecx, value in edx; sub_86D2E0): slot 93 (value, 1); its result.
    int CallSlot93(DWORD_PTR dwValue);
    // sub_928730 (out in eax, quest in ecx; sub_86D3A0, sub_86F9B0, sub_86FAB0): a copy of +0x570.
    // Returns pOut.
    BASIC_QUEST_570* Get570(BASIC_QUEST_570* pOut);
    // sub_928740 (quest in eax, value in cx; sub_86A710): +0x570 = value, +0x572 = 1. Returns the
    // quest.
    CBasicQuest* Set570(WORD wValue);
    // sub_928760 (quest in ecx, first in edx, second pushed; sub_86DEB0, sub_86E120): slot 70
    // (second, first); its result.
    INT_PTR CallSlot70(DWORD_PTR dwFirst, DWORD_PTR dwSecond);
    // sub_928780 (quest in ecx, value in edx; sub_86E060): slot 59 (value); its result.
    int CallSlot59(DWORD_PTR dwValue);
    // sub_927A30 (quest in ecx, player in edx; C129, chunk 140): slot 61 (StartQuest) of the
    // player; its result.
    int CallSlot61(IGObj* pPlayer);
    // sub_9286B0 (quest in ecx, NPC in edx, player pushed; C129, chunk 134): slot 65 (PayQuest)
    // (player, NPC, 1); its result.
    int CallSlot65(DWORD_PTR dwNPC, IGObj* pPlayer);
    // sub_928790 (quest in ecx, value in edx; sub_86E120): slot 63 (value, 0); its result.
    INT_PTR CallSlot63(DWORD_PTR dwValue);
    // Obj::GetField_0x308 / Obj::GetField_0x300 (quest in eax; sub_86E120): +0x308 / +0x300.
    sQuestCondition* Get308() const;
    DWORD Get300() const;

    // sub_929660 (code name in ecx, quest in edx; Provided by chunk 73): the missions of the
    // quest (m_vecMission) built from the mission data of the code name.
    void BuildMissions(const char* pszCodeName);

private:
    // The quest script functions get the quest's NPC handlers and the objects of the event
    // (the head of slots 22, 32, 40, 43, 58, 61, 62, 63; inlined in the binary).
    void PrepareScriptData(IGObj* pPlayer, IGObj* pObj, int nKind);
    // "%s()" / "%s(%d,%d,\"%s\")" of the script function run in the quest scripts' state; a
    // failure asserts. The result.
    bool RunScript(int nFunc);
    bool RunScript(int nFunc, int nKind, IGObj* pObj);
    // The player's event handlers of the quest's missions and timers (slots 58 / 61; the
    // switch on the mission kinds is the same code in both).
    void RegisterMissionHandlers(IGObj* pPlayer, sBasicQuestHandlers* pHandlers,
                                 sBasicQuestData* pData, BOOL bMarkMissions);
    // The mission loop of slots 17 / 19 (bInit: slot 17's variant) and their common tail.
    BOOL SetupMissionHandlers(BOOL bInit);
    int FinishSetup();
    // The gold / exp / SP per item of a gather mission (slot 65, inlined twice).
    void PayPerItem(IGObj* pPlayer, IGObj* pNPC, const sQuestMission1* pMission,
                    int nCount);
    // Every stack of the item code name taken from the player (InquireSameItem 2 / 1 / 0,
    // DelItem_EXT with dwArg6); FALSE when a deletion fails (the WORD result is not 1). The
    // second form starts from a total the caller already asked for.
    BOOL DeleteItemStacks(IGObj* pPlayer, const char* pszCodeName, DWORD dwArg6);
    BOOL DeleteItemStacks(IGObj* pPlayer, const char* pszCodeName, DWORD dwArg6, int nTotal);
protected:
    // The index of the NPC the code name of pNPC is (m_pNPCList), m_nCount without one
    // (also used by CQNO_RM_OLDWOMAN_4).
    int FindNPCIndex(IGObj* pNPC);

private:
    // The quest's code name as a C string (the short-string buffer below 16 characters).
    const char* CodeName() const
    {
        return m_strCodeName.c_str();
    }

public:
    // +030: the NPCs of LuaQuestInsertNpc (BuildMissions copies up to the script's NPC count;
    // C124 split of the placeholder m_ab030[0x14], offsets unchanged).
    const char*                 m_apszNPCCodeName[5]; // +030 not set by the constructor
    CQuestScriptHost            m_ScriptHost;       // +044 sub_869AE0
    // +048 .. +2C7: the 16 menu strings per NPC (BuildMissions, from the script block's
    // m_aapszMenu; C124 split of the placeholder m_ab048[0x280], offsets unchanged).
    const char*                 m_aapszNPCMenu[10][16]; // +048
    const char*                 m_apszScriptFunc[10]; // +2C8 QUEST_SCRIPT_*
    int                         m_nScriptFuncCount; // +2F0
    CEventHandlerLinks          m_HandlerLinks;     // +2F4 sub_63CD10 / sub_63CD60
    DWORD                       m_bReady;           // +300 1 after slot 17 / 19
    DWORD                       m_dw304;            // +304
    sQuestCondition*            m_pCondition;       // +308
    BYTE                        m_byBlockOperation; // +30C 1: event 20 blocks 0x60000
    BYTE                        m_ab30D[3];         // +30D
    sQuestNPCList*              m_pNPCList;         // +310
    CGObjChar*                  m_apNPC[8];         // +314 found by slot 72 / 74
    DWORD_PTR                   m_adwNPCHandler01[8]; // +334 the handlers of the NPC events
    DWORD_PTR                   m_adwNPCHandler10[8]; // +354
    DWORD_PTR                   m_adwNPCHandler11[8]; // +374
    DWORD_PTR                   m_adwNPCHandler60[8]; // +394
    DWORD                       m_bContents;        // +3B4 slot 69 updates the contents string
    DWORD                       m_dwContentsText;   // +3B8
    sQuestNPCList*              m_pNPCList2;        // +3BC
    ValueListMap                m_mapValueList;     // +3C0 sub_92AE60 (values new'd vectors)
    std::vector<std::string>    m_vecMissionNPC;    // +3CC
    std::vector<std::string>    m_vecNPC2;          // +3DC
    std::vector<sQuestMissionHead*> m_vecMission;   // +3EC
    RewardMap                   m_mapReward;        // +3FC sub_92B040, keyed by m_byRewardKey
    std::vector<std::string>    m_vecPreQuest;      // +408 needed with m_abPreQuestCount
    BYTE                        m_abPreQuestCount[8]; // +418 1 (the achievement counts)
    std::vector<std::string>    m_vecFinishedQuest; // +420 status 5 and no achievement
    std::vector<std::string>    m_vecRunningQuest;  // +430 in progress (1, 7, 8)
    std::vector<std::string>    m_vecNoAchievementQuest; // +440 no achievement
    std::vector<std::string>    m_vecAnyPreQuest;   // +450 one of them achieved
    std::vector<std::string>    m_vec460;           // +460
    std::vector<CMissionBase*>  m_vecMissionHandler; // +470 by mission (the static handlers)
    DWORD                       m_bEvent17;         // +480 the player event 17 is used
    DWORD                       m_dw484;            // +484 the reward choices (slot 57)
    DWORD                       m_bOneKillPerEvent; // +488 0: event 6 stops at the first kill
    DWORD                       m_dw48C;            // +48C 1
    BYTE                        m_ab490[4];         // +490
    BYTE                        m_byRewardIndexCount; // +494
    BYTE                        m_byRewardKey;      // +495
    BYTE                        m_ab496[2];         // +496
    DWORD_PTR                   m_adwTalkMenuTitle[8]; // +498 per NPC (more than one NPC)
    BYTE                        m_ab4B8[8];         // +4B8
    // +4C0: the talk texts and the single NPC's talk menu title (slot / event users).
    const char*                 m_pszTalkProgress;  // +4C0 [304] the quest is running
    const char*                 m_pszTalkAccept;    // +4C4 [305] accepted
    const char*                 m_pszTalkNoReward;  // +4C8 [306] the reward does not fit
    const char*                 m_pszTalkCannot;    // +4CC [307] cannot pay the missions
    const char*                 m_pszTalkReward;    // +4D0 [308] the reward window
    const char*                 m_pszTalkGiveAgain; // +4D4 [309] the give-again page (C131)
    const char*                 m_pszTalkFail;      // +4D8 [310] the items do not fit
    DWORD                       m_dw4DC;            // +4DC
    DWORD_PTR                   m_dwTalkMenuTitle;  // +4E0 [312] the single NPC's title
    const char*                 m_pszChatComplete;  // +4E4 [313] completed
    DWORD                       m_dw4E8;            // +4E8
    const char*                 m_pszTalkRepeat;    // +4EC [315] the repeat count is used up
    const char*                 m_pszChatTimeOver;  // +4F0 [316] the time is over
    const char*                 m_pszChatDeliver;   // +4F4 [317] the deliver items given
    const char*                 m_pszTalkStarted;   // +4F8 [318] counted accept
    const char*                 m_pszTalkParty;     // +4FC [319] the party condition fails
    // +500: "SN_TALK_COMMON_OK", "_ACCEPT", "_DENY", "_PREVIOUS", "_NEXT", "_REWARD" (the
    // answer lists of the menus start here: one answer at +500, two at +504).
    const char*                 m_apszAnswer[6];
    // +518 [326]: a text CQNO_TQ_ORNAMENT_3's setup stores ("_06", the give-again answer its
    // talk passes as a literal; no reader known yet; C131 split of m_ab518[0x28]).
    const char*                 m_psz518;           // +518
    BYTE                        m_ab51C[0x24];      // +51C
    DWORD                       m_bRepeatable;      // +540 the start ignores the achievement
    DWORD                       m_bRetryAfterDrop;  // +544 a dropped quest may start again
    BYTE                        m_ab548[0x20];      // +548
    sQuestCatchMonster*         m_pCatchMonster;    // +568
    BYTE                        m_by56C;            // +56C 1: the events 26 / 27 handlers
    BYTE                        m_ab56D[3];         // +56D
    BASIC_QUEST_570             m_570;              // +570 1 / 1
};

C_ASSERT(FIELD_OFFSET(CBasicQuest, m_ScriptHost) == 0x44);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_apszScriptFunc) == 0x2C8);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_HandlerLinks) == 0x2F4);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_bReady) == 0x300);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_pCondition) == 0x308);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_apNPC) == 0x314);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_adwNPCHandler01) == 0x334);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_adwNPCHandler60) == 0x394);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_pNPCList2) == 0x3BC);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_mapValueList) == 0x3C0);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_vecMission) == 0x3EC);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_mapReward) == 0x3FC);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_abPreQuestCount) == 0x418);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_vecMissionHandler) == 0x470);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_dw484) == 0x484);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_byRewardKey) == 0x495);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_adwTalkMenuTitle) == 0x498);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_pszTalkProgress) == 0x4C0);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_dwTalkMenuTitle) == 0x4E0);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_pszTalkParty) == 0x4FC);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_apszAnswer) == 0x500);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_bRepeatable) == 0x540);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_pCatchMonster) == 0x568);
C_ASSERT(FIELD_OFFSET(CBasicQuest, m_570) == 0x570);

// The quests with a C++ class of their own (QSP_*_EXINVENTORY_*, QNO_TQ_FINDTHIEF_*, ...; one
// .h / .cpp per quest under Quest\): a CBasicQuest built with the quest's code name; the
// class adds only its vftable (its own slots come with the quest's chunk; SetupConfig, slot 55,
// is declared here and defined there).
#define BASIC_QUEST_CLASS(Class)                                                            \
    class Class : public CBasicQuest                                                        \
    {                                                                                       \
    public:                                                                                 \
        explicit Class(const char* pszCodeName)                                             \
            : CBasicQuest(pszCodeName)                                                      \
        {                                                                                   \
        }                                                                                   \
        virtual int SetupConfig();                                                          \
    };

// A named parameter of a quest ("MATTR_LUCK", "MATTR_ATHANASIA", ...; 0x24 bytes). The copy
// constructor (sub_91B2B0: the string, then +1C and +20) is the compiler's.
struct sQuestParam
{
    // sub_91B8A0 (__stdcall)
    sQuestParam()
        : m_dwValue(0), m_dw20(0)
    {
    }

    std::string m_strName;          // +00
    DWORD       m_dwValue;          // +1C
    DWORD       m_dw20;             // +20
};

C_ASSERT(sizeof(sQuestParam) == 0x24);

#pragma pack(push, 1)

// The head of the mission objects of a quest (the vector +0x3EC of the quest, filled by
// sub_929660 by mission kind; packed). +00 the quest, +04 the owner, +08 the mission index.
struct sQuestMissionHead
{
    sQuestMissionHead()
        : m_dw04(0), m_by08(0), m_dw11(1)
    {
    }

    DWORD_PTR   m_dwQuest;          // +00 not set by the constructors
    DWORD       m_dw04;             // +04
    BYTE        m_by08;             // +08
    DWORD       m_dw09;             // +09
    DWORD_PTR   m_dw0D;             // +0D
    DWORD       m_dw11;             // +11 1

    // m_dwQuest as what it holds (C124m: the mission handlers call its slots 11 / 12 / 40).
    Quest::CGameServer* GetServer() const
    {
        return (Quest::CGameServer*)m_dwQuest;
    }
};

C_ASSERT(sizeof(sQuestMissionHead) == 0x15);

// The mission object of kind 12 (0x3A bytes, packed).
struct sQuestMission12 : public sQuestMissionHead
{
    // sub_91B9E0 (object in edi): the head, the set, then the members in the order below.
    sQuestMission12();

    DWORD_PTR   m_dw15;             // +15
    BYTE        m_by19;             // +19 the victim's minimum level (C124m: IsTarget)
    BYTE        m_by1A;             // +1A its maximum level, 0: none
    BYTE        m_by1B;             // +1B 3; else the victim's country must be this
    BYTE        m_by1C;             // +1C 3; else the victim's country must not be this
    BYTE        m_byCount;          // +1D the BYTEs used of +1E
    BYTE        m_ab1E[6];          // +1E the job states (GetJobState) counted
    BYTE        m_by24;             // +24 2 (any); else the victim's gender
    std::set<WORD> m_setWord;       // +25 the regions counted
    DWORD       m_dw31;             // +31 the kills needed
    BYTE        m_by35;             // +35 the kill counter (0 .. 2) of sBasicQuestData
    DWORD       m_dw36;             // +36 1; the contents carry the mission
};

C_ASSERT(FIELD_OFFSET(sQuestMission12, m_setWord) == 0x25);

C_ASSERT(sizeof(sQuestMission12) == 0x3A);

// The mission objects built by the quest setups (chunks 81, 101, 104, 120, 121: operator new,
// the constructor, then the quest's values). The kind in the name is the one their callers
// store at +09. The constructors (record in eax) are defined in QEV_WINTER_EVENT_2009.cpp (the
// .obj range of their bodies); the members they leave alone are filled by the setups:
// +0D the contents string, +15 the NPC / monster code name.

// The mission object of kind 3 (0x121 bytes).
struct sQuestMission3 : public sQuestMissionHead
{
    // sub_872040: the head, then the members marked 0 / 1 below.
    sQuestMission3();

    DWORD_PTR   m_dw15;             // +015
    BYTE        m_by19;             // +019 0
    DWORD       m_adw1A[10];        // +01A 0
    DWORD_PTR   m_adw42[10];        // +042 item code names (not set)
    BYTE        m_by6A;             // +06A 0
    DWORD       m_adw6B[10];        // +06B 0
    DWORD_PTR   m_adw93[11];        // +093 not set
    BYTE        m_byBF;             // +0BF 0, the talk count
    DWORD_PTR   m_adwC0[19];        // +0C0 talk strings (not set)
    DWORD       m_dw10C;            // +10C 1
    BYTE        m_by110;            // +110 0
    DWORD       m_dw111;            // +111 1
    DWORD       m_dw115;            // +115 0
    DWORD       m_dw119;            // +119 0
    DWORD       m_dw11D;            // +11D 0
};

C_ASSERT(FIELD_OFFSET(sQuestMission3, m_adw42) == 0x42);
C_ASSERT(FIELD_OFFSET(sQuestMission3, m_adwC0) == 0xC0);
C_ASSERT(FIELD_OFFSET(sQuestMission3, m_dw10C) == 0x10C);
C_ASSERT(sizeof(sQuestMission3) == 0x121);

// The mission object of kind 4 (0x71 bytes).
struct sQuestMission4 : public sQuestMissionHead
{
    // sub_8720D0: the head, the eleven DWORDs +19 and +6D zero.
    sQuestMission4();

    DWORD_PTR   m_dw15;             // +15
    DWORD       m_adw19[11];        // +19 0
    DWORD_PTR   m_adw45[10];        // +45 item code names (not set)
    DWORD       m_dw6D;             // +6D 0
};

C_ASSERT(FIELD_OFFSET(sQuestMission4, m_adw45) == 0x45);
C_ASSERT(sizeof(sQuestMission4) == 0x71);

// The mission object of kind 6 (0xA7 bytes).
struct sQuestMission6 : public sQuestMissionHead
{
    // sub_872110: the head, then the members marked 0 / 1 below.
    sQuestMission6();

    DWORD_PTR   m_dw15;             // +15
    DWORD_PTR   m_dw19;             // +19 not set
    BYTE        m_by1D;             // +1D 0
    DWORD_PTR   m_adw1E[19];        // +1E talk strings (not set)
    BYTE        m_by6A;             // +6A 0
    DWORD       m_dw6B;             // +6B 1
    DWORD_PTR   m_adw6F[14];        // +6F 0
};

C_ASSERT(FIELD_OFFSET(sQuestMission6, m_by6A) == 0x6A);
C_ASSERT(sizeof(sQuestMission6) == 0xA7);

// The mission object of kind 8 (0x7E bytes): kind 4's members and four more.
struct sQuestMission8 : public sQuestMission4
{
    // sub_872170: kind 4's values (inlined), then the members below.
    sQuestMission8();

    DWORD       m_dw71;             // +71 1
    DWORD       m_dw75;             // +75 1
    BYTE        m_by79;             // +79 0
    DWORD_PTR   m_dw7A;             // +7A 0
};

C_ASSERT(FIELD_OFFSET(sQuestMission8, m_dw71) == 0x71);
C_ASSERT(sizeof(sQuestMission8) == 0x7E);

// The mission objects the CBasicQuest slots read whose constructors come with sub_929660
// (chunk 73). Only the members the slots read are named; the rest is kept by offset.

// The mission of kind 1 (gather an item from monsters).
struct sQuestMission1 : public sQuestMissionHead
{
    // Inlined in BuildMissions (operator new(0x25A)): the head, then the members marked 0 / 1.
    sQuestMission1()
        : m_nMonsterCount(0), m_dw10D(0), m_dw245(1), m_bTakeAll(1), m_byPayKind(0),
          m_nGoldPerItem(0), m_nExpPerItem(0), m_nSPExpPerItem(0)
    {
    }

    DWORD_PTR   m_dwNPCCodeName;    // +015 the NPC the mission is paid at
    int         m_nMonsterCount;    // +019 0
    // C124: m_adwMonster[10] + m_ab045[0x1F8] split by BuildMissions' copies (offsets kept).
    DWORD_PTR   m_adwMonster[60];   // +01D monster code names
    DWORD       m_dw10D;            // +10D 0
    BYTE        m_ab111[60];        // +111
    float       m_afDropRatio[60];  // +14D
    int         m_nItemNeed;        // +23D
    DWORD_PTR   m_dwItemCodeName;   // +241
    DWORD       m_dw245;            // +245 1
    DWORD       m_bTakeAll;         // +249 1; the pay takes every item, not the extra ones
    BYTE        m_byPayKind;        // +24D 0; 1: gold / exp per extra item
    int         m_nGoldPerItem;     // +24E 0
    int         m_nExpPerItem;      // +252 0
    int         m_nSPExpPerItem;    // +256 0
};

C_ASSERT(FIELD_OFFSET(sQuestMission1, m_dw10D) == 0x10D);
C_ASSERT(FIELD_OFFSET(sQuestMission1, m_afDropRatio) == 0x14D);
C_ASSERT(sizeof(sQuestMission1) == 0x25A);

C_ASSERT(FIELD_OFFSET(sQuestMission1, m_nItemNeed) == 0x23D);
C_ASSERT(FIELD_OFFSET(sQuestMission1, m_nSPExpPerItem) == 0x256);

// The mission of kind 2 (kill monsters).
struct sQuestMission2 : public sQuestMissionHead
{
    // Inlined in BuildMissions (operator new(0x152)): the head, then the members marked 0 / 1.
    sQuestMission2()
        : m_nMonsterCount(0), m_dw109(0), m_by14D(0), m_dw14E(1)
    {
    }

    int         m_nMonsterCount;    // +015 0
    DWORD_PTR   m_adwMonster[60];   // +019 monster code names (C124: was [10])
    DWORD       m_dw109;            // +109 0
    BYTE        m_ab10D[60];        // +10D
    DWORD       m_dw149;            // +149
    BYTE        m_by14D;            // +14D 0
    DWORD       m_dw14E;            // +14E 1
};

C_ASSERT(FIELD_OFFSET(sQuestMission2, m_dw109) == 0x109);
C_ASSERT(sizeof(sQuestMission2) == 0x152);

// The mission of kind 9 (a different quest cleared; 0x1D bytes). Inlined constructor.
struct sQuestMission9 : public sQuestMissionHead
{
    sQuestMission9()
        : m_dw15(0)
    {
    }

    DWORD_PTR   m_dw15;             // +15 0
    const char* m_pszQuestCodeName; // +19
};

C_ASSERT(sizeof(sQuestMission9) == 0x1D);

// The mission of kind 10 (change an item).
struct sQuestMission10 : public sQuestMissionHead
{
    // Inlined in the quest setups (operator new(0x26), C127 CQNO_EU_EASTEU_1): the head, +19 0,
    // +21 1, +25 0.
    sQuestMission10()
        : m_dw19(0), m_dw21(1), m_by25(0)
    {
    }

    DWORD_PTR   m_dwItem2CodeName;  // +15
    DWORD_PTR   m_dw19;             // +19 the count of +15 (5 in CQNO_EU_EASTEU_1)
    DWORD_PTR   m_dwItemCodeName;   // +1D
    DWORD       m_dw21;             // +21 1
    BYTE        m_by25;             // +25 0
};

C_ASSERT(sizeof(sQuestMission10) == 0x26);

// The mission of kind 11 (the time limit; C124m). Its builder is not ported yet (not
// BuildMissions); CMissionTimeCheck reads only the contents flag +0x21, the rest is kept by
// offset (the size is unknown).
struct sQuestMission11 : public sQuestMissionHead
{
    DWORD       m_adw15[3];         // +15
    DWORD       m_dw21;             // +21 the contents carry the mission
};

C_ASSERT(FIELD_OFFSET(sQuestMission11, m_dw21) == 0x21);

// The mission of kind 13 (a talisman collection).
struct sQuestMission13 : public sQuestMissionHead
{
    // Inlined in BuildMissions (operator new(0x21)): the head, the three DWORDs zero (C124).
    sQuestMission13()
        : m_dw15(0), m_pszThemeCodeName(NULL), m_dw1D(0)
    {
    }

    DWORD_PTR   m_dw15;             // +15
    const char* m_pszThemeCodeName; // +19 the collection book theme
    DWORD       m_dw1D;             // +1D (C124)
};

C_ASSERT(sizeof(sQuestMission13) == 0x21);
#pragma pack(pop)

// A world ID and layer pair, both 1 when constructed.
struct sQuestWorldLayer
{
    // Inlined in the dynamic initializer sub_AD0840.
    sQuestWorldLayer() : wWorldID(1), wLayer(1) {}

    WORD        wWorldID;           // +00
    WORD        wLayer;             // +02
};

C_ASSERT(sizeof(sQuestWorldLayer) == 4);

// 0xD24594: the three world / layer pairs of the quest QNO_TQ_BAEKRYOUNG_17 (CQNO_TQ_BAEKRYOUNG_17
// ::vf103 puts entry 0 into its GAMEWORLD_CREATE_REQUEST; OnUpdate / OnLeaveWorld search the
// world IDs up to 0xD245A0). Dynamic initializer sub_AD0840 (all six WORDs 1, eax 1).
const int BAEKRYOUNG17_WORLD_LAYER_COUNT = 3;

extern sQuestWorldLayer g_aBaekryoung17WorldLayer[BAEKRYOUNG17_WORLD_LAYER_COUNT];

// ---------------------------------------------------------------------------------------------
// Chunk 59: helpers of the quest script bindings (0x915420 .. 0x92CAC0)

class IGObj;

// 0xD6750C (first 0xD67510): the quest and event objects of the quest scripts (C141: CQuestBase*,
// the registry pushes the events and the boxes too; QuestScripts_Initialize). Its dynamic
// initializer is not identified yet (defined in BasicQuest.cpp).
extern std::vector<CQuestBase*> g_vecBasicQuest;

// sub_9186A0: the number of quests of g_vecBasicQuest (0 when it never held a block).
int BasicQuest_GetCount();

// sub_9154E0 (cdecl; C141: the sort predicate of QuestScripts_Initialize over g_vecBasicQuest; the
// second argument is read at [esp+8] after a push, the ebx IDA saw is only saved): the quest level
// (slot 14 of g_pEventGameServer, as a BYTE) of A's code name is below the one of B's.
bool QuestEntry_LessByLevel(CQuestBase* pA, CQuestBase* pB);

namespace Quest { class CGameServer; }

// 0xC826F8: the quest game server sub_916430 stores after the quest list (C141; not read by
// the ported code yet).
extern Quest::CGameServer* g_pQuestListGameServer;

// The quest script registry (C141; BasicQuest.cpp, 0x915470 .. 0x916A30).
// sub_9155B0 (server in eax): the event objects first: the guild support and Pandora scrolls,
// the four Chinese boxes; the 2008 Kisaeng event with the shard's flag event (slot 39 +0x98)
// and the winter event 2009 with g_bWinterEvent2009 (slot 38's block +0x4C).
void QuestScripts_RegisterEvents(Quest::CGameServer* pServer);
// sub_915680: the 190 quest / event objects with a C++ class (the binary's order).
void QuestScripts_RegisterObjects();
// sub_916330 (code name pushed, passed on in edx): a new CQuestAType pushed. TRUE.
BOOL QuestScripts_CreateQuest(const char* pszCodeName);
// sub_9163B0 (code name pushed, passed on in edx): a new CEventAType pushed. TRUE.
BOOL QuestScripts_CreateEvent(const char* pszCodeName);
// sub_916430 (__cdecl): the event scripts loaded and "EVENT_LIST()" run: a CEventAType per
// listed event; then the quest scripts and "QUEST_LIST()": a CQuestAType per listed quest. 0.
int QuestScripts_LoadLists(Quest::CGameServer* pServer);
// sub_916710 (__cdecl): both script states loaded again and both lists run; every object of
// g_vecBasicQuest (slot 15 for the first) set up from the event list (slot 18) / quest list
// (slot 19) or itself (slot 17), then registered at the quest manager (Quest::CGameServer slot
// 19) and logged. eax: &g_vecBasicQuest.
std::vector<CQuestBase*>* QuestScripts_InitializeAll(Quest::CGameServer* pServer);
// sub_915470 (Quest::Initialize): the registry with g_pQuestGameServer (also copied to
// g_pEventGameServer), sorted by level, and g_GetHaveQuestID as the quest manager's event
// handler (slot 33). 1.
BYTE QuestScripts_Initialize();

// sub_915530 (item in ebx, object in esi; the quest scripts of 0x8A3000 ..): while the object
// has items of the kind (slot 137 InquireSameItem with 1), the slot of one (slot 137 with 0)
// is deleted (slot 140 DelItem_EXT with the count); a result other than 1 stops.
void QuestScript_RemoveItems(DWORD_PTR dwItem, IGObj* pObj);
