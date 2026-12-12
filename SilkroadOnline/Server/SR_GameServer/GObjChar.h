#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <set>
#include <vector>

#include "BSNet/Session.h"
#include "SR_GameServer/AsyncJobMgr.h"
#include "SR_GameServer/GCharAutoCommandActor.h"
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/GCharAbnormalStatusMgr.h"     // Provided by GS24 (branch wt/gs24)
#include "SR_GameServer/GObjMoverByCmd.h"                 // Provided by GS20b (branch wt/gs20b)
#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/ParamKeeper.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "BSNet/ScheduledCallbacker.h"

class CCmdSource;
class CGItem;
class IBindingOptionOP;
namespace Skill
{
struct sSkillActor;
struct sSkillActorData;
struct sSkillPreEngageData;
}

class CTimedJobManager;
struct RefSkill;
class CGStorageOP;
class CInstanceChar;
class CMsg;

namespace Skill
{
struct sSingleHitResult;
struct sTargetHitResult;
}

// GObjChar.cpp: the character (CGObjChar), the base of the players, the NPCs, the monsters, the
// COS and the siege objects: HP / MP, the motion and body states, the scheduler, the command
// source, the class link, the share of the party and the helpers of its parts.
// CGObjChar::Recover (GObjExtern.h), CGObjPC::PumpNetMsg (GameExtern.h) and CGObjChar::GetRestrictState
// ..
// CGObjChar::IsStatus6State (GMsgFilter.h) are defined in GObjChar.cpp.

// The pointers to members of CGObjChar (scheduler callbacks) are 8 bytes (two bases).
class __multiple_inheritance CGObjChar;

class CMsg;

// The message handlers of a character, indexed by the low 11 bits of the opcode (0xCCF110, 8-byte
// member pointers; zero in the image, filled by CHAR_MSG_TABLE_INIT in GObjChar_2.cpp).
typedef int (CGObjChar::*PFN_CHAR_MSG_HANDLER)(CMsg* pMsg);

// The characters are linked in CClassLink<CGObjChar> (0xC825F0 .. 0xC82604); its Unlink
// (sub_4AB4B0) asserts a list without a head.
// The specialisation precedes the CClassLink<> member, so every Unlink instantiation sees it.
template <>
struct CClassLinkTraits<CGObjChar>
{
    enum { bAssertHead = 1 };
};

// ---------------------------------------------------------------------------------------------
// The party data the share slots read (owned by the party part).

#pragma pack(push, 1)
// slot 76 (GetPartyInfo) of a character fills it (0x21 bytes, sub_4A7630 / sub_4A7680 are the
// constructor and destructor: only the vector is initialised).
struct GOBJ_PARTY_INFO
{
    BYTE                    ab00[0x0C];     // +00
    BYTE                    byFlags;        // +0C bit 0: a party, bit 1: shared
    BYTE                    ab0D[4];        // +0D
    std::vector<DWORD>      vecMemberJID;   // +11
};

// The share of a party (0x16 bytes, sub_4A65D0 / sub_4A7BB0): the members in turn (kind 0),
// or by the slots of the members.
struct GOBJ_PARTY_SHARE
{
    GOBJ_PARTY_SHARE()
    {
        byNext = 0;
        byKind = 0;
        dw02 = 0;
    }

    BYTE                    byNext;         // +00 the next member of kind 0
    BYTE                    byKind;         // +01 0 .. 5
    DWORD                   dw02;           // +02 passed to slot 424 of the member
    std::vector<DWORD>      vecMemberJID;   // +06
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(GOBJ_PARTY_INFO, byFlags) == 0x0C);
C_ASSERT(FIELD_OFFSET(GOBJ_PARTY_INFO, vecMemberJID) == 0x11);
C_ASSERT(sizeof(GOBJ_PARTY_INFO) == 0x21);
C_ASSERT(FIELD_OFFSET(GOBJ_PARTY_SHARE, vecMemberJID) == 0x06);
C_ASSERT(sizeof(GOBJ_PARTY_SHARE) == 0x16);

// ---------------------------------------------------------------------------------------------
// The parts of a character owned by other dumps (declared here with what this part calls).

// CParamKeeper (+0x1EC, 0x814 bytes): GParamKeeper.h. CGStorage (+0x1C10 / +0x1C34, 0x24
// bytes each): GStorage.h.

// CGCharSkillBlock (+0xA30, 0x300 bytes): GCharSkillBlock.h.


// CGCharAutoCommandActor (+0x1BC0, 0x34 bytes) and CGCharAutoNavigator (+0x1BF4, 0x1C bytes):
// GCharAutoCommandActor.h / GCharAutoNavigator.h (GS26).

// The bits of the dirty flags +0xA0E (sub_4A87D0 ORs its argument; slot 211 calls slot 313 while
// set, 0x100: the abnormal states changed).
enum
{
    GOBJCHAR_DIRTY_ABNORMAL = 0x100,
};

// ---------------------------------------------------------------------------------------------
// CGObjChar (vftable 0xAEC0A4, 397 slots; CBase at +4 with vftable 0xAEC6DC): runtime class
// 0xADEB7C ("CGObjChar", 0x1CA0 bytes, no factory, base CGObjMobile). Slots 310, 333, 346 and
// 362 are pure. The bodies of slots 306, 307, 317, 318, 356, 357, 394 .. 396 are of GS45, of
// slots 376 .. 385 of GS26.

class CGObjChar : public CGObjMobile
{
    BS_DECLARE_RUNTIME_CLASS(CGObjChar)                 // CBase slot 0 (0x4A6A40)

public:
    // sub_4A6AD0 (__stdcall; CGObjNPC::ctor, CGObjPC::ctor)
    CGObjChar();
    // sub_4A6C60 (CBase slot 1 0x4AC6E0, the deleting destructor; CGObjNPC / CGObjPC dtor)
    virtual ~CGObjChar();

    // sub_4A6DC0 (slot 0): CGObjMobile::Reset, the four schedules, the fields.
    virtual void Reset();                                   // 0
    // CGObjChar::vf59 (0x4A66D0): the name of the record (slot 11).
    virtual const char* GetCharName();                      // 59
    // CGObjChar::vf63 / vf64 (0x4AA590 / 0x4AA5B0): bytes 2 / 3 of the life state block.
    virtual BYTE GetMotionState();                          // 63
    virtual BYTE GetBodyMode();                             // 64
    // CGObjChar::vf65 (0x4AA5C0): the parameter of the parameter block.
    virtual float GetParam(WORD wParam);                    // 65
    // CGObjChar::vf66 / vf67 (0x4AA5E0 / 0x4AA5F0): HP / MP of the record.
    virtual int GetCurHP();                                 // 66
    virtual int GetCurMP();                                 // 67
    // CGObjChar::vf68 / vf69 (0x4A6830 / 0x4A6850): parameters 3 / 4.
    virtual int GetMaxHP();                                 // 68
    virtual int GetMaxMP();                                 // 69
    // CGObjChar::vf73 (0x4A6870): parameter 0.
    virtual BYTE GetLevel();                                // 73
    virtual void OutputChatMsg(const char* pszFormat, ...) {} // 87 (nullsub 0x66B100)
    // CGObjChar::vf92 (0x4AABF0): asserts.
    virtual BOOL OffsetExpPoint(int nArg1, DWORD_PTR dwValue, int nArg3, int nArg4, int nArg5,
                                INT_PTR nArg6);                 // 92
    // CGObjChar::vf124 (0x4A9C80)
    virtual BYTE SetLifeState(BYTE byState, BYTE byArg2, float fTime); // 124
    // CGObjChar::vf125 (0x4A81D0): event 15 to the command source of a non-player.
    virtual void SetChangeObjActiveState();                 // 125
    // CGObjChar::vf130 (0x4AA600): the roll of the skill block.
    virtual int Zoe(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4); // 130
    // CGObjChar::vf147 (0x4A66E0): CharGender of the reference.
    virtual BYTE GetGender();                               // 147
    // CGObjChar::vf149 (0x4AA680): drops a new item at the character.
    virtual int ForceDropItem(DWORD_PTR dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD_PTR dwArg4,
                              DWORD dwArg5,
                              DWORD dwArg6, DWORD dwArg7, DWORD_PTR dwArg8); // 149
    // CGObjChar::vf156 (0x4A9550)
    virtual BOOL SetAvailableInteractionPerGObj(DWORD dwArg1); // 156
    // CGObjChar::vf172 (0x4A8260): CGObj::EnterWorld, then the last place.
    virtual BOOL EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2, float f,
                            DWORD dwFlag);                  // 172
    virtual int REH_OnTrapped(DWORD dwArg1, DWORD_PTR dwArg2, DWORD_PTR dwArg3) { return 0; } // 184
    // CGObjChar::vf194 (0x4A8770)
    virtual BOOL ConsumeHpMp(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 194
    // CGObjChar::vf197 (0x4A9F40)
    virtual BOOL UpdateHwanLevel(DWORD dwArg1);             // 197
    // CGObjChar::vf198 (0x4A9FC0)
    virtual BOOL SetBodyMode(BYTE byArg1, BYTE byArg2, float fArg3, DWORD dwArg4); // 198
    // CGObjChar::vf211 (0x4A88F0)
    virtual void Update(float fElapsed);                    // 211
    // CGObjChar::vf212 (0x4A6F40)
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);    // 212
    // CGObjChar::vf214 (0x4A72E0)
    virtual void Release();                                 // 214
    // CGObjChar::vf215 (0x4A8310)
    virtual void PostInitialize();                          // 215
    // CGObjChar::vf219 (0x4A8680): slot 9 of the world context controller.
    virtual void Despawn();                                 // 219
    // CGObjChar::vf227 (0x4A95A0)
    virtual void WriteAvailableInteractions(DWORD_PTR dwArg1, CMsg* pMsg); // 227
    // CGObjChar::vf291 / vf292 (0x4A9C70 / 0x4A9C60): CGObjMobile's.
    virtual BYTE ReadMoveState(CMsg* pMsg);                 // 291
    virtual void WriteMoveState(CMsg* pMsg, BYTE byValue);  // 292
    // CGObjChar::vf293 (0x4A9B70)
    virtual void WriteStateToStream(CByteStream* pStream, int nMode); // 293
    // CGObjChar::vf299 (0x4A9410): the link, then slot 323 with 1 (CGObj's is not called).
    virtual void SetRegionLink(void* pLink, DWORD dwArg2);  // 299
    // CGObjChar::vf300 (0x4A9430)
    virtual void StopMove(float fAngle, int nArg2);         // 300
    // CGObjChar::vf303 (0x4AA3C0)
    virtual void SetSpeedMode(BYTE byMode);                 // 303

    // The slots of CGObjChar
    virtual int DieDefault();                               // 306 GS45 (0x529DE0)
    virtual int DieInSiege();                               // 307 GS45 (0x52D010)
    // CGObjChar::vf308 (0x4A72B0): the command source (asserted to be unset).
    virtual BOOL SetCmdSource(CCmdSource* pSource);         // 308
    // CGObjChar::vf309 (0x4AAC00)
    virtual int UseTeleport(const DWORD* pTarget, int nFlag); // 309
    // The mask and the levels of the abnormal states (GS24, CGCharAbnormalStatusMgr).
    virtual void WriteVitalInfo(BYTE byMode, CMsg* pMsg) = 0; // 310
    virtual void OnDeath(DWORD_PTR dwArg1) {}                   // 311 (nullsub 0x9BF500)
    // sub_4A66B0 (0x4A66B0): asserts.
    virtual int OffsetItemDurability(DWORD dwArg1, DWORD dwArg2); // 312 (asserts, 0)
    // CGObjChar::vf313 (0x4A8510): the HP / MP / abnormal change message (0x3057).
    virtual BYTE SendVitalChange();                         // 313
    // CGObjChar::vf314 (0x4AA410): the walk / run speeds (0x30D0).
    virtual void UpdateSpeed();                             // 314
    // CGObjChar::vf315 (0x4AA530): parameter 140 (0x3200).
    virtual void SendParam140();                            // 315
    // CGObjChar::vf316 (0x4A73F0)
    virtual void OnRelationNotify(CGObjChar* pChar, DWORD dwFlags); // 316
    virtual INT_PTR TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                                      INT_PTR nArg5);  // 317 GS45
    // 318 GS45
    virtual int TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5);
    // CGObjChar::vf319 (0x4A7500): slot 10 of the world context controller.
    // 319
    virtual INT_PTR TakeDamage(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5);
    // CGObjChar::vf320 (0x4A7180): the save of a player or a COS.
    virtual void BackupDB(INT_PTR nArg1, int nArg2, DWORD dwGameID); // 320
    virtual int vf321() { return 1; }                       // 321 (0x5ECFD0)
    // 322 (nullsub 0x934DA0)
    virtual void OnDamageDealt(DWORD_PTR dwArg1, DWORD dwArg2, DWORD_PTR dwArg3) {}
    // CGObjChar::vf323 (0x4A8660): the relation manager notifies.
    virtual void NotifyRelations(DWORD dwFlags);            // 323
    // CGObjChar::vf324 / vf325 / vf326 (0x4A7540 / 0x4A76F0 / 0x4A7C20): the event of a
    // kill (4, 53) or a pick (6) for the target or the party.
    virtual void RaisePartyEvent(CGObjChar* pTarget, BYTE byKind); // 324
    virtual void SharePartyEvent(CGObjChar* pTarget, BYTE byKind); // 325
    virtual void DistributePartyEvent(GOBJ_PARTY_SHARE* pShare, CGObjChar* pTarget, BYTE byKind, int nArg4); // 326
    // CGObjChar::vf327 (0x4A80B0): the two objects in one world and 1000 apart at most.
    virtual BOOL IsInShareRange(CGObj* pObj1, CGObj* pObj2); // 327
    // CGObjChar::vf328 (0x4A81B0): the next member, 0 after the last.
    virtual BYTE NextShareIndex(BYTE byIndex, BYTE byCount); // 328
    // 329 (0x4A66C0)
    virtual int vf329(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD_PTR dwArg3) { return 0; }
    // 330 (0x4A66C0)
    virtual int vf330(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD_PTR dwArg3) { return 0; }
    virtual void vf331(DWORD dwArg1, DWORD dwArg2) {}       // 331 (nullsub 0x9371F0)
    // CGObjChar::vf332 (0x4A68B0): slot 13 of the record.
    virtual int GetRefObjDword250();                        // 332
    virtual INT_PTR vf333(DWORD_PTR dwArg1) = 0;                    // 333
    virtual void SendCharStats() {}                         // 334 (nullsub 0x66B100)
    virtual int IsGM() { return 0; }                        // 335 (0x559C70)
    virtual int IsRiding() { return 0; }                    // 336 (0x559C70)
    virtual int IsTraderSideJob() { return 0; }             // 337 (0x559C70)
    virtual int IsThiefSideJob() { return 0; }              // 338 (0x559C70)
    virtual int IsJobEnemy(DWORD_PTR dwArg1) { return 0; }      // 339 (0x537ED0)
    virtual int GetUserExtra4(DWORD_PTR dwArg1) { return 0; }   // 340 (0x537ED0)
    virtual int GetUserExtra3(DWORD_PTR dwArg1) { return 0; }   // 341 (0x537ED0)
    // CGObjChar::vf342 (0x4A9DF0): byte 4 of the life state block.
    virtual void SetAsyncQueryPending(BYTE byValue);        // 342
    // CGObjChar::vf343 (0x4A9D00)
    virtual void SetMotionState(BYTE byState, BYTE byNext, float fTime); // 343
    // CGObjChar::vf344 (0x4A68C0): BCRadius of the reference.
    virtual WORD GetBCRadius();                             // 344
    // CGObjChar::vf345 (0x4A83F0)
    virtual void InitParams();                              // 345
    virtual void LoadRefParams(DWORD dwArg1) = 0;           // 346
    virtual int vf347() { return 0; }                       // 347 (0x559C70)
    // CGObjChar::vf348 (0x4AA340)
    virtual void StopActions(BYTE byValue);                 // 348
    virtual int CreateInventory(DWORD_PTR dwArg1) { return 1; } // 349 (0x677A00)
    // CGObjChar::vf350 .. vf354 (0x4A68E0 .. 0x4A6930): the two storages of the character:
    // the item of a slot (sub_4B8000 CGStorage::GetItem) and CGStorage::ItemExists (sub_4B8970)
    // from slot 0.
    virtual CGItem* GetInventoryItem(int nSlot);            // 350
    virtual BOOL InventoryHasItem();                        // 351
    virtual int CreateAvatarInventory(DWORD_PTR dwArg1) { return 1; } // 352 (0x677A00)
    virtual CGItem* GetAvatarInventoryItem(int nSlot);      // 353
    virtual BOOL AvatarInventoryHasItem();                  // 354
    // CGObjChar::vf355 (0x4A98A0)
    virtual int IsEnemy(INT_PTR nArg, BYTE byValue);            // 355
    virtual int IsEnemyDefault(DWORD_PTR dwArg1);               // 356 GS45 (0x5299E0)
    virtual int IsEnemyInSiege(DWORD_PTR dwArg1);               // 357 GS45 (0x52CAB0, jumps to 356)
    virtual void OnCmd(CMsg* pMsg) {}                       // 358 (nullsub 0x9BF500)
    virtual float vf359() { return 1.0f; }                  // 359 (0x9A7330)
    // CGObjChar::vf360 (0x4AAB40)
    virtual BOOL IsCasting();                               // 360
    // CGObjChar::vf361 (0x4A8D20): the last place, then the position (0x3028).
    virtual void BroadcastPosition();                       // 361
    virtual void RegenerateHPMP() = 0;                      // 362
    virtual void vf363() {}                                 // 363 (nullsub 0x66B100)
    virtual void OnTick1s() {}                              // 364
    virtual void OnTick10s() {}                             // 365
    virtual void OnTick60s() {}                             // 366
    virtual void OnTick600s() {}                            // 367
    virtual void OnTick30s() {}                             // 368
    virtual void OnRelationDetached(DWORD_PTR dwArg1, DWORD dwArg2) {} // 369 (nullsub 0x9371F0)
    // CGObjChar::vf370 (0x4AAF00)
    virtual void ReleaseRelations();                        // 370
    virtual int HasAmmo() { return 1; }                     // 371 (0x5ECFD0)
    virtual int vf372() { return 1; }                       // 372 (0x5ECFD0)
    virtual void OnAsyncQueryResult(DWORD_PTR dwArg1, DWORD dwArg2) {} // 373 (nullsub 0x9371F0)
    // 374 (0x559C70): the timed job manager (CGObjPC / CGObjCOS_Pet), NULL here.
    virtual CTimedJobManager* vf374() { return NULL; }
    virtual INT_PTR vf375(DWORD dwArg1) { return 0; }           // 375 (0x537ED0)
    // GObjCharMsg.cpp (GS26, 0x4B0D70 .. 0x4B21E0): the message slots; 0 where the original
    // leaves eax.
    virtual int DispatchMsg(CMsg* pMsg);                    // 376
    virtual int OnMoveRequest(CMsg* pMsg);                  // 377
    virtual int OnMoveToPlaceRequest(CMsg* pMsg);           // 378
    virtual int OnStopRequest(CMsg* pMsg);                  // 379
    virtual int OnTurnRequest(CMsg* pMsg);                  // 380
    virtual int OnMotionRequest(CMsg* pMsg);                // 381
    virtual int OnChatRequest(CMsg* pMsg);                  // 382 the chat request
    virtual int OnSkillRequest(CMsg* pMsg);                 // 383
    virtual int OnEmotionRequest(CMsg* pMsg);               // 384
    virtual int OnAutoCommandRequest(CMsg* pMsg);           // 385
    // sub_825E50 (0x825E50): asserts.
    virtual void StorageOperation(DWORD_PTR dwArg1);            // 386
    virtual WORD CheckPickItem(DWORD dwArg1) { return 2; }  // 387 (0x4A6980)
    // CGObjChar::vf388 (0x4AA310): the message filter.
    virtual int FilterMsg(CMsg* pMsg);                      // 388
    // CGObjChar::vf389 (0x4A69A0): linked in the class list.
    virtual void LinkClass();                               // 389
    // CGObjChar::vf390 (0x4AB3D0)
    virtual void OnRemoveRequested();                       // 390
    // CGObjChar::vf391 (0x4A73D0): linked in the class list; 1.
    virtual int OnTownGuardCreated();                       // 391
    virtual int vf392(DWORD_PTR dwArg1) { return 1; }           // 392 (0x677A00)
    // CGObjChar::vf393 (0x4AA640): slot 5 of the world context controller.
    virtual int CheckAttackable(INT_PTR nArg1, int nArg2, INT_PTR nArg3); // 393
    // 394 GS45 (0x5291D0)
    virtual int CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3);
    // 395 GS45 (0x52BF80, jumps to 394)
    virtual int CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3);
    // 396 GS45 (0x528D70)
    virtual int CheckAttackableInBattleArena(INT_PTR nArg1, int nArg2, INT_PTR nArg3);

    // Non-virtual helpers of GObjChar.cpp
    CInstanceChar* GetCharRecord()
    {
        return (CInstanceChar*)m_pRecord;
    }
    // sub_4A66F0 / sub_4A6790 (value in eax, character in esi): HP / MP clamped to 0 .. max
    // (a negative max logs the CLAMP line 364 / 369 of GObjChar.h).
    void SetCurHP(int nHP);
    void SetCurMP(int nMP);
    // sub_4A6940 (CGObjChar::vf377): the place becomes the last place.
    void SaveLastPlace();
    // sub_4A6990 (schedule 0.3 s): the asynchronous jobs.
    void UpdateAsyncJobs();
    // sub_4A8340 (character in eax, kind in ebx): the state change message (0x30BF).
    void SendStateChange(int nKind, BYTE byValue);
    // sub_4A8420 (schedule 5 s): a character away from its last place moves back (slot 361).
    void CheckLastPlace();
    // sub_4A87D0 (HP in eax, character in ecx): adds HP / MP and sets the dirty flags when they
    // changed.
    WORD OffsetHPMP(int nHP, int nMP, WORD wFlags);
    // sub_4A86A0 (__stdcall): HP / MP reduced by parameters 143 / 144, then OffsetHPMP.
    WORD Recover(int nHP, int nMP, WORD wFlags);
    // sub_4A8AD0 (__stdcall): the commands of the source.
    void PumpCmds();
    // sub_4A8C80: farther than fDist from the last place.
    BOOL IsAwayFromLastPlace(float fDist);
    // sub_4A98D0 (character in eax, argument in esi): slot 3 of the world context controller.
    int CallController3(INT_PTR nArg);
    // sub_4A9900 (schedule 0.3 s): the skill block and the abnormal states.
    void UpdateStates();
    // sub_4A9A10 / sub_4A9A90 (character in edi): the rolls of the skill part on the
    // equipment slots 6 / 7 (slot 312).
    void RollStorageState(const int* pnArgs);
    void RollBeserkState(BYTE byKind, int nLevel);
    // sub_4A9E20 (character in esi): the hwan level of the record.
    void SetRecordHwanLevel(BYTE byLevel);
    // sub_4A9F70 (character in eax): the hwan level message (0x30DF).
    void SendHwanLevel(BYTE byLevel);
    // sub_4AAB60 (character in ecx) and its tests (character in eax).
    BYTE GetRestrictState();
    BOOL IsFrozenState();
    BOOL IsStatus14State();
    BOOL IsStatus6State();
    // sub_4AB030 / sub_4AB060 (character in esi / ebx): the parameters of a hwan bonus.
    void ApplyHwanBonus(DWORD dwKind, float fValue);
    void RemoveHwanBonus(DWORD dwKind);
    // sub_4AB240 (__stdcall): the mask and the highest level of the modifiers.
    void RecalcModifiers();
    // sub_4AB2F0 / sub_4AB350 / sub_4AB390: the binding option operators 1 .. 3.
    void CreateBindingOptionOP(BYTE byIndex);
    void ReleaseBindingOptionOP(BYTE byIndex);
    IBindingOptionOP* GetBindingOptionOP(int nIndex);

    // GObjCharMsg.cpp (GS26): sub_4B0DD0 (__thiscall) a message without a handler is logged and
    // dropped (0); sub_4B1480 (character in eax) the motion change of a move request.
    int OnUnhandledMsg(CMsg* pMsg);
    void ChangeMotion(BYTE byMotion);

    // GObjCharMsg.cpp (GS26): the scheduler callbacks (0x4AC6B0 .. 0x4AC710).
    void OnSchedule1s();                                    // sub_4AC6B0
    void OnSchedule30s();                                   // sub_4AC6C0
    void OnSchedule10s();                                   // sub_4AC6D0
    void OnSchedule4s();                                    // sub_4AC6F0
    void OnSchedule60s();                                   // sub_4AC700
    void OnSchedule600s();                                  // sub_4AC710

public:
    CClassLink<CGObjChar>               m_Link;             // +178 slots 389 / 391
    CCmdSource*                         m_pCmdSource;       // +188 slot 308
    CScheduledCallbacker<CGObjChar, float>    m_Scheduler;        // +18C
    CGObjRelationMgr                    m_RelationMgr;      // +1A0
    CAsyncJobMgr                        m_AsyncJobMgr;      // +1D8
    CParamKeeper                        m_Param;            // +1EC
    int                                 m_nLastHP;          // +A00 slot 313
    int                                 m_nLastMP;          // +A04
    DWORD                               m_dwLastAbnormal;   // +A08
    BYTE                                m_bySendAbnormal;   // +A0C
    BYTE                                m_padA0D;           // +A0D
    WORD                                m_wDirty;           // +A0E slot 211 sends while set
    GOBJ_PLACE                          m_LastPlace;        // +A10
    DWORD                               m_dwLastAttackerID; // +A28
    BYTE                                m_byRegenMP;        // +A2C 1 after slot 0
    BYTE                                m_byRegenHP;        // +A2D 1 after slot 0
    BYTE                                m_padA2E[2];        // +A2E
    CGCharSkillBlock                    m_SkillBlock;       // +A30
    CGCharAbnormalStatusMgr             m_AbnormalStatus;   // +D30
    CGCharAutoCommandActor              m_AutoCommandActor; // +1BC0
    CGCharAutoNavigator                 m_AutoNavigator;    // +1BF4
    CGStorage                           m_Inventory;        // +1C10 slots 350 / 351
    CGStorage                           m_AvatarInventory;  // +1C34 slots 353 / 354
    BYTE                                m_byHwanLevel;      // +1C58 slot 197
    BYTE                                m_pad1C59[3];       // +1C59
    IBindingOptionOP*                   m_apBindingOptionOP[4]; // +1C5C 1 .. 3 used
    BYTE                                m_byAllowFilter;    // +1C6C slot 355
    BYTE                                m_pad1C6D[3];       // +1C6D
    DWORD                               m_dw1C70;           // +1C70
    DWORD                               m_dw1C74;           // +1C74
    std::set<BYTE>                      m_setInteractionPerGObj; // +1C78 slots 156 / 227
    BOOL                                m_bModified;        // +1C84 sub_4AB100
    DWORD                               m_dwModifierMask;   // +1C88 OR of the modifiers
    DWORD                               m_dwModifierMax;    // +1C8C highest of the modifiers
    std::vector<void*>                  m_vecModifier;      // +1C90 (+0x304 of each: mask, level)

public:
    // Former free functions (R4b, CGObjChar placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGObjChar.
    // sub_4A8200 (player in edi, object in esi): the same object, or a player and its COS.
    BOOL IsSelfOrOwnCOS(CGObjChar* pObj);                   // 0x4A8200
    // sub_4A8E10 (ID in eax; character, out, filter pushed): the object of the ID for a command of
    // the character; 1 when it is in range, 0 no object (or a player of another party), 3 the type
    // filter or the region, 4 too far.
    WORD FindTarget(DWORD dwTargetID, CGObjChar** ppTarget, DWORD dwTypeFilter); // 0x4A8E10
    // sub_4A9050 (ID in eax, character in ecx; result, range, out pushed): the item on the ground a
    // character (or a pet for its owner) may pick up; the callers read *pwResult (1: yes).
    BOOL CanPickItem(DWORD dwItemID, WORD* pwResult, float fRange, CGObj** ppItem); // 0x4A9050
    // 0x4AA5A0 (IDA's CGObjPC::GetField_0x1C58; character in eax): m_byHwanLevel (+0x1C58).
    BYTE GetHwanLevel();                                    // 0x4AA5A0
    // sub_4AB100 (flag in eax, __stdcall character and object; sub_5829D0, sub_5830B0): adds or
    // removes an object that changes the character (its +0x304: mask, level).
    void SetModifier(BOOL bAdd, void* pObj);                // 0x4AB100
    // sub_4AC890 (character in eax): parameter 33 (the default attack range) as a WORD.
    WORD GetDefaultRange();                                 // 0x4AC890
    // sub_4B16A0 (message in ecx, text in esi; GObjCharMsg.cpp, CGObjChar::vf382 and
    // CGItemExpendable::vf307): the text of a chat request, cut to 0x80 characters with "..."
    // appended.
    static void ReadChatText(CMsg* pMsg, std::string& strText); // 0x4B16A0
    // sub_4DF290 / sub_4E0130 / sub_4E01C0: the return points (the last two FALSE without one).
    // sub_4E0130 / sub_4E01C0: character in ecx, region in edx, position in eax, world pushed
    // (ret 4); the WORD / 3 floats of the record +0xCC / +0xD0 / +0xEE (B: +0xDC / +0xE0 / +0xF0).
    void ReturnToTown(int nZero);                           // 0x4DF290
    BOOL GetReturnPointA(WORD* pwRegion, Vector3* pPos, WORD* pwWorld); // 0x4E0130
    BOOL GetReturnPointB(WORD* pwRegion, Vector3* pPos, WORD* pwWorld); // 0x4E01C0
    // sub_5AA0C0 / sub_5AA480 / sub_5AA630: Skill::sSkillPreEngageData::Delete, Skill::sSkillPreEngageData::
    // Read / Write (SkillData.h). CheckSkillPreEngageCondition_2 / sub_58CC70 (Skill_CheckTargets):
    // SkillEngage.h.
    // sub_4EAD40 (out in eax, character in ecx): the TypeID of the equipped weapon (bits 11 .. 15:
    // the weapon kind).
    WORD* GetWeaponTypeID(WORD* pOut);                      // 0x4EAD40
    // sub_4EAD80 (out in eax, player in ecx): the TypeID of the item in inventory slot 7 (the
    // shield / second hand), 0 without one or for a broken one.
    WORD* GetSlot7TypeID(WORD* pOut);                       // 0x4EAD80
    // sub_4EADC0 (index in eax, player in edx, out in ecx): the TypeID of the equipment of the
    // armour slot of the index (the table 0xC63F44: 0x80000000, 0, 2, 1, 4, 3, 5); 0 for an index
    // above 6, an empty slot, an item that is not an equipment or a broken one.
    WORD* GetArmorTypeID(int nIndex, WORD* pOut);           // 0x4EADC0
    // sub_4EAE20 (out in eax, player in ecx): the TypeID of the item in avatar slot 4, 0 without
    // one.
    WORD* GetAvatarSlot4TypeID(WORD* pOut);                 // 0x4EAE20
    BOOL HasCartAndJobState1();                             // 0x4EC860
    // sub_4F10D0 (character in eax): the structure value (slot 402 of the target) can be used.
    BOOL CanUseStructure(DWORD dwValue);                    // 0x4F10D0
    // sub_50CD80 (__stdcall; the NPC requests 0x510250 .. 0x515340): the character offers the
    // interaction kind (the set +0x1C78); kind 0 asserts.
    BOOL HasInteraction(BYTE byKind);                       // 0x50CD80
    // sub_5106D0 (character in eax; sub_594AC0): the menu end to the players observing the
    // character, then every observer leaves.
    void EndObserverMenus();                                // 0x5106D0
    // sub_5165F0 (player in eax; GObjPC_Select.cpp): the character the first relation of the player
    // observes (+0x1A8 the relations), NULL without one.
    static CGObj* GetFirstTarget(CGObjPC* pPC);             // 0x5165F0
    // sub_5237A0 (character in ecx, one argument; GObjPC_Trijob.cpp): the trijob value of the
    // character when nValue is not 0, else 0.
    BYTE Sub5237A0(int nValue);                             // 0x5237A0
    // sub_5874D0 (target in esi): the damage factor of the monster's kind (slot 192: 0 normal 1.0,
    // 1 1.3, else logged 1.0; kept in 0.1 .. 10) for its class (slot 75: 4 .. 6 x1.5, 7 x1.8, 2
    // and unknown classes 1.0).
    float GetMonsterClassFactor();                          // 0x5874D0
    DWORD GetCurSkillID();                                  // rewrite helper
    BYTE GetLifeStateByte(int nIndex);                      // rewrite helper
    // sub_4B3740 (ID in eax, the block +0x1EC of the character in edi; GParamKeeper.cpp): a value of
    // the parameter keeper.
    float GetRefParam(DWORD dwID);                          // rewrite helper
    WORD GetRefRunSpeed();                                  // rewrite helper
    BOOL IsDeadOrGone();                                    // rewrite helper
    // The safe body mode test of the attack checks (inlined): the character in body mode 2 or the
    // target in 2 .. 4 (0x3020).
    BOOL IsSafeBodyMode(CGObjChar* pTarget);                // rewrite helper
    void RefreshIfPC();                                     // rewrite helper

public:
    // Former free functions (R4b3, CGObjChar): the GS address of the body when it has one copy,
    // else see the comment at the definition (SR_ShardManager address).
    // sub_4E0B20 / sub_4E0B50 / sub_4E0C10 / sub_4E0C60 / sub_4F0C90
    // sub_4E0B50: character in eax, dwData in edi (freed when the teleport state equals b2 and dw
    // is 5), the other four pushed (ret 0x10).
    void SetJobState(BYTE byValue);                         // SM address at the definition
    // SM address at the definition
    void SetTeleportState(DWORD_PTR dwData, BYTE b2, BYTE b3, float f, DWORD dw);
    void SetStateByte11(BYTE byValue);                      // SM address at the definition
    void SetStateByte13(BYTE byValue);                      // SM address at the definition
    void ApplyJobEquipMove();                               // 0x4F0C90
    // sub_589C60 (character in esi): TRUE for a mercenary, the siege objects 1, 4 (slot 243) and 3
    // (slot 245) and a monster. Only the first test checks the pointer.
    int IsMercenarySiegeOrMonster();                        // SM address at the definition
    // sub_589CC0 (character in esi): sub_589C60 with "alive (life state 1) siege object 1" first.
    int IsAliveSiegeOrMonster();                            // SM address at the definition
    void ApplySetItemOptLevel2ThisGroup(INT_PTR nValue, void* pArg); // SM address at the definition
    BYTE* GetBlockA30();                                    // SM address at the definition
    int GetHP();                                            // SM address at the definition
    BYTE GetMobRarity();                                    // SM address at the definition
    BYTE GetMurderState();                                  // SM address at the definition
    DWORD GetObjectID();                                    // SM address at the definition
    const Vector3* GetPlacePos();                           // SM address at the definition
    const GOBJ_POSITION* GetPosition(GOBJ_POSITION* pBuffer); // SM address at the definition
    DWORD GetRefID();                                       // SM address at the definition
    BYTE* GetSkillBlock();                                  // SM address at the definition
    int IsMob();                                            // SM address at the definition
    BYTE& SendAbnormalFlag();                               // SM address at the definition
    // sub_58E540 (target in eax; ZoeZoeRnd.cpp): TRUE when the character can be knocked down:
    // its reference allows it (Knockdown bit 0), it is not down already (motion 8); a player
    // not riding (life state +0x0E 1 asserts a ride), not in motion 18 / 4 and without a shield;
    // the owner of a vehicle / cart not riding.
    BYTE CanKnockDown();
    // GObjRelationMgr.cpp (rewrite helper): the X / Z offset to another character
    // (RegionID::GetOffset, sub_430AD0, with the regions of sub_485C10).
    void GetOffsetTo(Vector3* pOut, CGObjChar* pTo);

protected:
    // The bodies of slots 169 / 170 of CGObjNPC and CGObjPC (sub_4C48D0 / sub_4C4940, folded by
    // the linker; GObjNPC.cpp): 0x3026 {13, game ID, text} / {15, game ID, text, the arguments}
    // to the region; nothing for an empty text (or no arguments). The slots return the 0 left
    // in eax.
    BOOL SendProxyChat(DWORD_PTR dwText);
    BOOL SendProxyChatArgs(DWORD_PTR dwText, DWORD_PTR dwArgs);
};

C_ASSERT(FIELD_OFFSET(CGObjChar, m_Link) == 0x178);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_pCmdSource) == 0x188);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_Scheduler) == 0x18C);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_RelationMgr) == 0x1A0);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_AsyncJobMgr) == 0x1D8);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_Param) == 0x1EC);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_nLastHP) == 0xA00);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_wDirty) == 0xA0E);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_LastPlace) == 0xA10);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_SkillBlock) == 0xA30);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_AbnormalStatus) == 0xD30);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_AutoCommandActor) == 0x1BC0);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_AutoNavigator) == 0x1BF4);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_Inventory) == 0x1C10);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_byHwanLevel) == 0x1C58);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_apBindingOptionOP) == 0x1C5C);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_setInteractionPerGObj) == 0x1C78);
C_ASSERT(FIELD_OFFSET(CGObjChar, m_vecModifier) == 0x1C90);
C_ASSERT(sizeof(CGObjChar) == 0x1CA0);

// ---------------------------------------------------------------------------------------------
// Helpers of the other parts in GObjChar.cpp

// sub_4A6A50: CGStorageOP::GetByType (GStorageOP.h).

// sub_4A8D90 (__cdecl): TypeID1 .. 4 of wFilter (0: any) match wTypeID.
BOOL TypeID_MatchFilter(DWORD dwTypeID, DWORD dwFilter);
// sub_4AB370: CGObjChar::ApplySetItemOptLevel2ThisGroup (GItemEquip.h).

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjChar.cpp calls. Raw offsets are fields of the derived
// classes (CGObjPC, CGObjCOS, CGObjNPC) until those are declared.

class CReferenceData;
class CFlagWorldManager;
class CBattleArenaManager;
class CSiegeFortressMgr;
class CDBTable;
class CDBRecord;

// GS59: sub_580110 / sub_580120 (manager in eax) jump to slot 1 / slot 4 of the object +0x3C of
// the quest manager with the arguments of the caller: the event IDs of the object / the IDs
// of kind 53.
namespace Quest { class CQuestManager; }
// GS56 / GS59: the event IDs every kill / pick is shared for (0xCE25FC; RegisterQuest,
// sub_57FFE0, adds to it).
extern std::vector<DWORD> g_vecGlobalEventID;
// CGObjPC +0x21A4 / +0x21A8 / +0x21AC (the fixed walk and run speeds) are m_Transform's
// bFixedSpeed / fWalkSpeed / fRunSpeed, +0x1CA0 (set when a talk starts, slot 227) m_bTalking
// (GObjPC.h).
// j_STL_tree_Xiter_56 on +0x1CE8 is CGObjPC_COSManager::GetCart (the cart, NULL without one;
// its slot 219 is Despawn). sub_4DF050 is CGObjPC::Disconnect (GameWorldExtern.h).
// sub_4F0420 (count in eax, player in ecx, the items pushed): the talk menu to the player.
struct GOBJ_TALK_MENU_ITEM
{
    DWORD_PTR   adw[3];
};
// CGObjNPC (GS37 ..): sub_4C93D0 (__stdcall NPC, player), sub_4C95C0 (NPC in eax, out
// pushed), slot 400 (+0x640, CGObjNPCNPC::OnTalkStart). The talk menu items are
// CGObjNPCNPC::m_vecTalkMenu (+0x1D24).
// sub_645790 / sub_669DD0: CFlagWorldManager::GetKisaengFlag (FlagWorld.h) /
// CBattleArenaManager::GetNPCFlags (BattleArena.h).
// sub_62ED60 / sub_62EDF0: CSiegeFortressMgr::HasStruct / CSiegeFortressMgr::HasActiveStruct
// (SiegeFortress.h).
// The slots of the world context controller (GameWorldContextEX +0x64):
// CWorldContextController (WorldContextController.h).
// GS95: the binding option operators (sub_66B110 / sub_66BED0 / sub_66E150: a block of the
// class pool with m_bInUse 1; IBindingOptionOP, BattleArenaInfoFlag.h). Released with slot 2.
IBindingOptionOP* BindingOptionOP_New1();
IBindingOptionOP* BindingOptionOP_New2();
IBindingOptionOP* BindingOptionOP_New3();
// One bonus of a hwan level (CReferenceData::GetHwanBonus).
struct GOBJ_HWAN_BONUS
{
    DWORD   dwKind;         // +0 'DABR' / 'UDPS' (HWAN_BONUS_*)
    BYTE    byValue;        // +4
    BYTE    pad5[3];
};
// GS6 / DB: sub_42FC40 (the CreaterName column of the item record +0x34), sub_845D00 (list in
// eax, table in ecx, record pushed: the binding options of a new item), sub_972210 (table in
// ecx, record pushed: the record back to its table).
// GItemRecord_SetCreaterName: CInstanceItem::SetColumn of CreaterName (sub_42FC40, record +0x34; LINKGAP pass 3).
// BindingOptionList_Apply: CInstanceItem::CreateRentInfo (sub_845D00: rent row in eax, table in ecx, record pushed; asm 0x4AA98F; LINKGAP pass 3).
// DBTable_ReleaseRecord: CDBTable::FreeRecord (sub_972210 = GatewayServer 0x477CA0; LINKGAP pass 3).
// GS27: the static storage operators (0xC66A98 .. 0xC66AE8).
class CGPCInventoryOP;
class CGNPCInventoryOP;
class CGCOSInventoryOP;
class CGAvatarInventoryOP;
class CGChestOP;
class CGGuildChestOP;
class CGMagicCubeStorageOP;
extern CGStorageOP          g_StorageOP;                // 0xC66A98
extern CGPCInventoryOP      g_PCInventoryOP;            // 0xC66AA0
extern CGNPCInventoryOP     g_NPCInventoryOP;           // 0xC66AAC
extern CGCOSInventoryOP     g_COSInventoryOP;           // 0xC66AB8
extern CGAvatarInventoryOP  g_AvatarInventoryOP;        // 0xC66AC4
extern CGChestOP            g_ChestOP;                  // 0xC66AD0
extern CGGuildChestOP       g_GuildChestOP;             // 0xC66ADC
extern CGMagicCubeStorageOP g_MagicCubeStorageOP;       // 0xC66AE8

// The 8-byte member pointer of CGObjChar makes the entries 24 bytes, as in the original.
typedef CScheduledCallbacker<CGObjChar, float> CGObjCharScheduler;
C_ASSERT(sizeof(CGObjCharScheduler::SCHEDULE) == 0x18);
