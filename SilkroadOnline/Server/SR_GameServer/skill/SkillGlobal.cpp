
#include <list>

#include "BSLib/thread/ScriptState.h"           // g_QuestScriptState
#include "ServerFramework/Trigger.h"            // ServerFramework::CTrigger::OnTrigger
#include <map>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GSkillObject.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "ServerCommon/ShardDB.h"              // GetSingleton_CShardDB (kind 3 summon)
#include "SR_GameServer/CmdSrcNet.h"           // CCmdSource::OnEvent
#include "SR_GameServer/Party.h"               // CParty, sPartyMember
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/skill/SkillGlobal.h"

#include <string.h>
#include <string>
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestManager.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"
#include "SR_GameServer/QuestScriptLua.h"          // QuestScript_LoadFiles
#include "NavMesh_new/RegionManagerBody.h"
#include <math.h>
#include <stdlib.h>
#include <vector>
#include "BSNet/IBSNet.h"
#include "Common/Framework/MassiveMsg.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/FMarketManager.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GCharAutoCommandActor.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPCState.h"
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/SkillData.h"              // Skill::sSkillActorData, sHealData, Skill::sLinkSkillData::New
#include "SR_GameServer/sTargetHitResult.h"       // Skill::sLinkSkillData
#include <set>
#include "SR_GameServer/Formulae.h"
#include "SR_GameServer/GObjPC_Calls.h"
#include "SR_GameServer/GPackageItem.h"
#include "SR_GameServer/GItem.h"
#include "NavMesh_new/RegionID.h"
#include "BSLib/DB/Database.h"
#include "SR_GameServer/GObjCOS.h"                // CGObjCOS::GetOwner

// ---------------------------------------------------------------------------------------------
// Defined elsewhere

// SkillAction_Kind0.cpp: the handler of the action kind 0 (CheckSkillPreEngageCondition, the
// attacks) and the destination of a moving attack (sub_5862E0).

// SkillAction_Kind3.cpp: the handler of the action kind 3 (sub_5830B0, the buffs and the
// lasting effects) with the tick of a summon (sub_582750) and the end of an action
// (sub_5829D0).

// SkillAction_Kind1.cpp: the handler of the action kind 1 (sub_5857B0, the ranged attacks with
// a projectile: the hit is sent at the end of the casting, the action ends when the projectile
// arrives; a player's 'cnsm' attack uses up ammunition).

const DWORD* g_pSkillParamPos = NULL;

namespace
{

const char s_szSkillGlobalFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\skill\\SkillGlobal.cpp";

inline const RefSkill* SkillRow(const RefSkill* pSkill)
{
    return pSkill;
}

inline RefSkill* SkillRow(RefSkill* pSkill)
{
    return reinterpret_cast<RefSkill*>(pSkill);
}

inline const DWORD*& SkillPtr(RefSkill* pSkill, int nOffset)
{
    return SkillRow(pSkill)->ParamValueAt(nOffset);
}

// The codes of sub_587630 with a fixed place (the compare tree of the original, sorted): the
// pointer to the values goes to wOffset, then byCount DWORDs (the code included) are skipped.
struct SKILL_PARAM_DEF
{
    DWORD   dwCode;
    WORD    wOffset;
    BYTE    byCount;
    BYTE    byKind;     // SKILLPARAM_*
};

const SKILL_PARAM_DEF s_aParamDef[] =
{
    { 'ao',    0x274, 1, SKILLPARAM_PTR   },
    { 'ar',    0x268, 3, SKILLPARAM_PTR   },
    { 'bl',    0x444, 6, SKILLPARAM_PTR   },
    { 'br',    0x278, 3, SKILLPARAM_FLAGS },
    { 'bu',    0x318, 4, SKILLPARAM_PTR   },
    { 'ca',    0x458, 4, SKILLPARAM_PTR   },
    { 'ck',    0x248, 2, SKILLPARAM_PTR   },
    { 'cr',    0x244, 3, SKILLPARAM_PTR   },
    { 'da',    0x240, 2, SKILLPARAM_PTR   },
    { 'dn',    0x44C, 5, SKILLPARAM_PTR   },
    { 'ds',    0x454, 5, SKILLPARAM_PTR   },
    { 'er',    0x27C, 3, SKILLPARAM_PTR   },
    { 'es',    0x314, 4, SKILLPARAM_PTR   },
    { 'fb',    0x310, 3, SKILLPARAM_PTR   },
    { 'fe',    0x43C, 4, SKILLPARAM_PTR   },
    { 'fz',    0x30C, 3, SKILLPARAM_PTR   },
    { 'hr',    0x24C, 3, SKILLPARAM_PTR   },
    { 'kb',    0x254, 3, SKILLPARAM_PTR   },
    { 'ko',    0x23C, 3, SKILLPARAM_PTR   },
    { 'mc',    0x288, 3, SKILLPARAM_PTR   },
    { 'my',    0x440, 5, SKILLPARAM_PTR   },
    { 'ps',    0x31C, 4, SKILLPARAM_PTR   },
    { 'pw',    0x2B4, 5, SKILLPARAM_FLAGS },
    { 'rt',    0x434, 4, SKILLPARAM_PTR   },
    { 'ru',    0x250, 2, SKILLPARAM_PTR   },
    { 'se',    0x430, 4, SKILLPARAM_PTR   },
    { 'sl',    0x438, 4, SKILLPARAM_PTR   },
    { 'st',    0x450, 4, SKILLPARAM_PTR   },
    { 'tb',    0x474, 5, SKILLPARAM_PTR   },
    { 'zb',    0x320, 3, SKILLPARAM_PTR   },
    { 'att',   0x230, 6, SKILLPARAM_FLAGS },
    { 'dar',   0x26C, 3, SKILLPARAM_FLAGS },
    { 'dru',   0x3E4, 3, SKILLPARAM_PTR   },
    { 'dtt',   0x420, 3, SKILLPARAM_PTR   },
    { 'gdr',   0x4C8, 2, SKILLPARAM_PTR   },
    { 'hpi',   0x2AC, 3, SKILLPARAM_PTR   },
    { 'mom',   0x57C, 5, SKILLPARAM_PTR   },
    { 'mpi',   0x2B0, 3, SKILLPARAM_PTR   },
    { 'msr',   0x590, 3, SKILLPARAM_PTR   },
    { 'nmf',   0x594, 1, SKILLPARAM_PTR   },
    { 'nmh',   0x598, 1, SKILLPARAM_PTR   },
    { 'pao',   0x350, 2, SKILLPARAM_PTR   },
    { 'skc',   0x490, 4, SKILLPARAM_FLAGS },
    { 'spi',   0x584, 2, SKILLPARAM_PTR   },
    { 'abir',  0x3F8, 3, SKILLPARAM_PTR   },
    { 'abnb',  0x41C, 2, SKILLPARAM_PTR   },
    { 'alcu',  0x4B4, 2, SKILLPARAM_PTR   },
    { 'apau',  0x2D8, 3, SKILLPARAM_PTR   },
    { 'apru',  0x2D4, 3, SKILLPARAM_PTR   },
    { 'atca',  0x3BC, 3, SKILLPARAM_PTR   },
    { 'bbuf',  0x360, 1, SKILLPARAM_PTR   },
    { 'bgra',  0x2F8, 3, SKILLPARAM_PTR   },
    { 'bldr',  0x58C, 4, SKILLPARAM_PTR   },
    { 'cbuf',  0x358, 1, SKILLPARAM_PTR   },
    { 'chcr',  0x368, 2, SKILLPARAM_PTR   },
    { 'cmcr',  0x36C, 2, SKILLPARAM_PTR   },
    { 'cnsm',  0x2A0, 4, SKILLPARAM_PTR   },
    { 'cshp',  0x46C, 7, SKILLPARAM_PTR   },
    { 'csit',  0x460, 5, SKILLPARAM_PTR   },
    { 'csmd',  0x468, 5, SKILLPARAM_PTR   },
    { 'csmp',  0x470, 7, SKILLPARAM_PTR   },
    { 'cspd',  0x464, 5, SKILLPARAM_PTR   },
    { 'cssr',  0x45C, 5, SKILLPARAM_PTR   },
    { 'cura',  0x334, 2, SKILLPARAM_PTR   },
    { 'curl',  0x410, 4, SKILLPARAM_PTR   },
    { 'curt',  0x40C, 3, SKILLPARAM_PTR   },
    { 'dcmp',  0x2A8, 2, SKILLPARAM_PTR   },
    { 'dcri',  0x42C, 2, SKILLPARAM_PTR   },
    { 'defp',  0x25C, 4, SKILLPARAM_PTR   },
    { 'defr',  0x260, 3, SKILLPARAM_PTR   },
    { 'dgmp',  0x4CC, 2, SKILLPARAM_PTR   },
    { 'dmgr',  0x418, 5, SKILLPARAM_PTR   },
    { 'dmgt',  0x3DC, 3, SKILLPARAM_PTR   },
    { 'dru2',  0x3E8, 3, SKILLPARAM_FLAGS },
    { 'dtnt',  0x3D0, 3, SKILLPARAM_PTR   },
    { 'dttp',  0x424, 3, SKILLPARAM_PTR   },
    { 'dura',  0x280, 2, SKILLPARAM_PTR   },
    { 'efta',  0x4B0, 1, SKILLPARAM_PTR   },
    { 'eshp',  0x298, 1, SKILLPARAM_PTR   },
    { 'esht',  0x29C, 3, SKILLPARAM_PTR   },
    { 'expi',  0x3EC, 3, SKILLPARAM_PTR   },
    { 'expu',  0x580, 3, SKILLPARAM_PTR   },
    { 'fitp',  0x578, 1, SKILLPARAM_PTR   },
    { 'heal',  0x324, 5, SKILLPARAM_PTR   },
    { 'hide',  0x428, 4, SKILLPARAM_PTR   },
    { 'hitm',  0x2C8, 1, SKILLPARAM_PTR   },
    { 'hntp',  0x48C, 1, SKILLPARAM_PTR   },
    { 'hst2',  0x2BC, 2, SKILLPARAM_PTR   },
    { 'hst3',  0x2C0, 2, SKILLPARAM_PTR   },
    { 'hste',  0x2B8, 2, SKILLPARAM_PTR   },
    { 'hwir',  0x4D0, 2, SKILLPARAM_PTR   },
    { 'hwit',  0x588, 2, SKILLPARAM_PTR   },
    { 'inti',  0x3F4, 3, SKILLPARAM_PTR   },
    { 'irgc',  0x2D0, 3, SKILLPARAM_PTR   },
    { 'lfst',  0x400, 2, SKILLPARAM_PTR   },
    { 'lkag',  0x47C, 3, SKILLPARAM_PTR   },
    { 'lkcp',  0x378, 2, SKILLPARAM_PTR   },
    { 'lkdd',  0x480, 2, SKILLPARAM_PTR   },
    { 'lkdh',  0x3E0, 4, SKILLPARAM_PTR   },
    { 'lkdr',  0x478, 4, SKILLPARAM_FLAGS },
    { 'lks2',  0x374, 1, SKILLPARAM_PTR   },
    { 'lnks',  0x370, 5, SKILLPARAM_PTR   },
    { 'luck',  0x4B8, 2, SKILLPARAM_PTR   },
    { 'mcap',  0x4A8, 3, SKILLPARAM_PTR   },
    { 'mscc',  0x4C0, 2, SKILLPARAM_PTR   },
    { 'msch',  0x4A4, 3, SKILLPARAM_PTR   },
    { 'msid',  0x4C4, 2, SKILLPARAM_PTR   },
    { 'mstc',  0x4BC, 2, SKILLPARAM_PTR   },
    { 'mwdt',  0x3D8, 2, SKILLPARAM_PTR   },
    { 'mwhh',  0x328, 2, SKILLPARAM_PTR   },
    { 'mwhs',  0x404, 2, SKILLPARAM_PTR   },
    { 'mwmh',  0x32C, 2, SKILLPARAM_PTR   },
    { 'mwtt',  0x3C4, 2, SKILLPARAM_PTR   },
    { 'nbuf',  0x35C, 1, SKILLPARAM_PTR   },
    { 'odar',  0x270, 3, SKILLPARAM_FLAGS },
    { 'onff',  0x284, 3, SKILLPARAM_PTR   },
    { 'ovl2',  0x37C, 2, SKILLPARAM_PTR   },
    { 'pcdu',  0x364, 3, SKILLPARAM_PTR   },
    { 'pchr',  0x498, 2, SKILLPARAM_PTR   },
    { 'pdm2',  0x238, 2, SKILLPARAM_PTR   },
    { 'pdmg',  0x234, 2, SKILLPARAM_PTR   },
    { 'php1',  0x348, 1, SKILLPARAM_PTR   },
    { 'pmdg',  0x340, 5, SKILLPARAM_PTR   },
    { 'pmdp',  0x344, 5, SKILLPARAM_PTR   },
    { 'pmhp',  0x338, 5, SKILLPARAM_PTR   },
    { 'pmmp',  0x33C, 5, SKILLPARAM_PTR   },
    { 'pmp1',  0x34C, 1, SKILLPARAM_PTR   },
    { 'pola',  0x304, 3, SKILLPARAM_PTR   },
    { 'puls',  0x384, 2, SKILLPARAM_PTR   },
    { 'pwdt',  0x3D4, 2, SKILLPARAM_PTR   },
    { 'pwtt',  0x3C0, 2, SKILLPARAM_PTR   },
    { 'qest',  0x49C, 5, SKILLPARAM_PTR   },
    { 'rcur',  0x414, 2, SKILLPARAM_PTR   },
    { 'real',  0x300, 4, SKILLPARAM_PTR   },
    { 'reat',  0x2FC, 3, SKILLPARAM_PTR   },
    { 'reqa',  0x3B8, 2, SKILLPARAM_PTR   },
    { 'reqc',  0x39C, 2, SKILLPARAM_PTR   },
    { 'reqn',  0x3B4, 1, SKILLPARAM_PTR   },
    { 'resu',  0x330, 3, SKILLPARAM_PTR   },
    { 'rhru',  0x2A4, 3, SKILLPARAM_PTR   },
    { 'rmut',  0x4AC, 2, SKILLPARAM_PTR   },
    { 'rpkt',  0x2CC, 1, SKILLPARAM_PTR   },
    { 'saps',  0x258, 3, SKILLPARAM_PTR   },
    { 'scls',  0x380, 2, SKILLPARAM_PTR   },
    { 'slcc',  0x494, 1, SKILLPARAM_PTR   },
    { 'spda',  0x264, 3, SKILLPARAM_PTR   },
    { 'stns',  0x448, 4, SKILLPARAM_PTR   },
    { 'stri',  0x3F0, 3, SKILLPARAM_PTR   },
    { 'summ',  0x308, 6, SKILLPARAM_PTR   },
    { 'tant',  0x3C8, 3, SKILLPARAM_PTR   },
    { 'tcmd',  0x488, 3, SKILLPARAM_PTR   },
    { 'tctc',  0x2C4, 1, SKILLPARAM_PTR   },
    { 'tel2',  0x2F0, 3, SKILLPARAM_PTR   },
    { 'tel3',  0x2F4, 3, SKILLPARAM_PTR   },
    { 'tele',  0x2EC, 3, SKILLPARAM_PTR   },
    { 'terd',  0x2DC, 2, SKILLPARAM_PTR   },
    { 'thld',  0x484, 2, SKILLPARAM_PTR   },
    { 'thrd',  0x2E0, 2, SKILLPARAM_PTR   },
    { 'tkss',  0x3FC, 2, SKILLPARAM_PTR   },
    { 'tnt2',  0x3CC, 3, SKILLPARAM_PTR   },
    { 'tpad',  0x2E8, 2, SKILLPARAM_PTR   },
    { 'tpdd',  0x2E4, 2, SKILLPARAM_PTR   },
    { 'tran',  0x408, 3, SKILLPARAM_PTR   },
    { 'trap',  0x4A0, 1, SKILLPARAM_PTR   },
};

// The second value of 'getv' (two DWORDs; the pointer to the second one).
struct SKILL_GETV_DEF
{
    DWORD   dwCode;
    WORD    wOffset;
};

const SKILL_GETV_DEF s_aGetvDef[] =
{
    { 'BDMD',  0x554 },
    { 'BLAT',  0x530 },
    { 'BSHP',  0x534 },
    { 'CBAT',  0x510 },
    { 'CBRA',  0x50C },
    { 'COAT',  0x4F0 },
    { 'DGAA',  0x524 },
    { 'DGAT',  0x51C },
    { 'DGHR',  0x520 },
    { 'DSCR',  0x550 },
    { 'DSER',  0x54C },
    { 'DTAT',  0x528 },
    { 'DTDR',  0x52C },
    { 'E1SA',  0x4D4 },
    { 'E2AA',  0x4DC },
    { 'E2AH',  0x4E0 },
    { 'E2SA',  0x4D8 },
    { 'EAAT',  0x4EC },
    { 'FIAT',  0x4F4 },
    { 'HLAT',  0x560 },
    { 'HLBP',  0x56C },
    { 'HLFS',  0x564 },
    { 'HLMD',  0x55C },
    { 'HLMI',  0x568 },
    { 'HLRU',  0x558 },
    { 'HLSM',  0x570 },
    { 'LIAT',  0x4F8 },
    { 'MAAT',  0x574 },
    { 'MUAT',  0x540 },
    { 'MUCR',  0x548 },
    { 'MUER',  0x544 },
    { 'RPBU',  0x508 },
    { 'RPDU',  0x500 },
    { 'RPTU',  0x504 },
    { 'SAAA',  0x538 },
    { 'STDU',  0x518 },
    { 'STSP',  0x514 },
    { 'TRAA',  0x53C },
    { 'WIMD',  0x4E4 },
    { 'WIRU',  0x4E8 },
};

const SKILL_PARAM_DEF* FindParamDef(DWORD dwCode)
{
    for (size_t i = 0; i < sizeof(s_aParamDef) / sizeof(s_aParamDef[0]); ++i)
    {
        if (s_aParamDef[i].dwCode == dwCode)
            return &s_aParamDef[i];
    }
    return NULL;
}

const SKILL_GETV_DEF* FindGetvDef(DWORD dwCode)
{
    for (size_t i = 0; i < sizeof(s_aGetvDef) / sizeof(s_aGetvDef[0]); ++i)
    {
        if (s_aGetvDef[i].dwCode == dwCode)
            return &s_aGetvDef[i];
    }
    return NULL;
}

// The first free of the five slots at nOffset, NULL when all are taken.
const DWORD** FindFreeSlot(RefSkill* pSkill, int nOffset)
{
    const DWORD** ppSlot = &pSkill->ParamValueAt(nOffset);
    for (int i = 0; i != 5; ++i, ++ppSlot)
    {
        if (!*ppSlot)
            return ppSlot;
    }
    return NULL;
}

// The basic attacks of sub_5893E0, in its order.
struct BASIC_ATTACK_DEF
{
    DWORD*      pdwID;
    const char* pszCodeName;
};

const BASIC_ATTACK_DEF s_aBasicAttack[] =
{
    { &g_adwBasicAttackSkillID[1],  "SKILL_PUNCH_01" },
    { &g_adwBasicAttackSkillID[2],  "SKILL_CH_SWORD_BASE_01" },
    { &g_adwBasicAttackSkillID[3],  "SKILL_CH_SWORD_BASE_01" },
    { &g_adwBasicAttackSkillID[6],  "SKILL_CH_BOW_BASE_01" },
    { &g_adwBasicAttackSkillID[4],  "SKILL_CH_SPEAR_BASE_01" },
    { &g_adwBasicAttackSkillID[5],  "SKILL_CH_SPEAR_BASE_01" },
    { &g_adwBasicAttackSkillID[7],  "SKILL_EU_SWORD_BASE_01" },
    { &g_adwBasicAttackSkillID[8],  "SKILL_EU_TSWORD_BASE_01" },
    { &g_adwBasicAttackSkillID[9],  "SKILL_EU_AXE_BASE_01" },
    { &g_adwBasicAttackSkillID[12], "SKILL_EU_CROSSBOW_BASE_01" },
    { &g_adwBasicAttackSkillID[13], "SKILL_EU_DAGGER_BASE_01" },
    { &g_adwBasicAttackSkillID[14], "SKILL_EU_HARP_BASE_01" },
    { &g_adwBasicAttackSkillID[10], "SKILL_EU_WAND_WARLOCK_BASE_01" },
    { &g_adwBasicAttackSkillID[11], "SKILL_EU_STAFF_BASE_01" },
    { &g_adwBasicAttackSkillID[15], "SKILL_EU_WAND_CLERIC_BASE_01" },
    { &g_dwChFortressWeaponSkillID, "SKILL_CH_FORTRESSWEAPON" },
    { &g_dwEuFortressWeaponSkillID, "SKILL_EU_FORTRESSWEAPON" },
};

CReferenceData::RefSkillMap& RefSkills()
{
    return GetSingleton_CGameReferenceData()->m_mapSkill;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// Provided by GS162 / GS189 / GS203: the quest scripts.

// sub_870590 (__cdecl): the quest script data back to its start values.
int QuestScriptData_Reset();

// sub_869B60: QuestScript_LoadFiles (QuestScriptLua.h).

// 0xD23718 is g_QuestScriptState; sub_976B70 is CScriptState::DoString (BSLib\thread\ScriptState.h).

// 0xC82624 (AISkill.cpp): the skill traces are logged.
extern DWORD g_bLogDeadSkill;

namespace
{

typedef std::vector<SKILLOBJ_TARGET> SkillTargetVector;

inline GOBJ_PLACE* PlaceOf(CGObj* pObj)
{
    return &pObj->GetPlace();
}

// A DWORD of a parameter as the original converts it (fild, +2^32 below 0).
inline double UnsignedToDouble(DWORD dwValue)
{
    return (double)dwValue;
}

// The ammunition of a 'cnsm' attack of a player: 'cnsm' +8 times 'mc' +4 (one when one is
// left); the new count to the client (0x3201) and the magazine reloaded. FALSE (no change)
// without usable ammunition.
BOOL UseAmmunition(CGObjChar* pChar, const RefSkill* pSkill)
{
    CGObjPC* pPC = (CGObjPC*)pChar;
    CGObj* pAmmo = GObj_Cast(pPC->GetAmmo());
    if (!pAmmo || !pAmmo->IsBullet())
        return FALSE;
    int nCount = pPC->GetAmmoCount();
    int nUsed = (int)pSkill->ParamValueAt(SKILLPTR_cnsm)[2];
    const DWORD* pMc = pSkill->ParamValueAt(SKILLPTR_mc);
    if (pMc)
        nUsed = pMc[1] * nUsed;
    if (nCount == 1 && nUsed > 1)
        nUsed = 1;
    nCount -= nUsed;
    if (nCount < 0)
        nCount = 0;
    CGObj* pObj = GObj_Cast(pChar);
    CMsg* pMsg = pObj->AllocMsgForPeer(0x3201);
    DWORD dwCount = (WORD)nCount;
    pMsg->WriteBytes(&dwCount, 2);
    pObj->SendMsgToPeer(pMsg);
    pPC->AutoReloadMagazine(nUsed);
    return TRUE;
}

}  // namespace

BYTE Quest::CQuestManager::Sub580A90(DWORD dwQuestID)
{
    CQuestBase* pQuest = FindQuest(dwQuestID);
    if (!pQuest)
        return 0;
    return pQuest->Slot10();
}

BYTE Quest::CQuestManager::Sub580AB0(DWORD dwArg1)
{
    CQuestBase* pQuest = FindQuest(dwArg1);
    if (!pQuest)
        return 0;
    return pQuest->Slot11();
}

// The count of the list is read once; the list itself on every step (checked access).
int Quest::CQuestManager::ResetScripts()
{
    LogPrintf(0x1000000, "Quest Script Data Reset Start");
    QuestScriptData_Reset();
    QuestScript_LoadFiles();
    g_QuestScriptState.DoString("QUEST_LIST()");
    int nCount = g_pQuestScriptData->m_ListB.m_nCount;
    for (int i = 0; i < nCount; ++i)
    {
        const BYTE* pRow = FindQuestByCodeName(
            g_pQuestScriptData->m_ListB.m_vecName.at(i).c_str());
        if (!pRow)
            continue;
        const RefQuest* pRef = (const RefQuest*)pRow;
        // A listed quest without a quest object is skipped (the original calls through NULL).
        CQuestBase* pQuest = FindQuest(pRef->ID);
        if (!pQuest)
            continue;
        pQuest->OnScriptReset13(pRef->ID, pRef->CodeName.c_str());
        pQuest->OnScriptReset14(pRef->ID, pRef->CodeName.c_str());
    }
    return LogPrintf(0x1000000, "Quest Script Data Reset End");
}

// sub_582750 (character in eax, action pushed): the summoned object (+0x64 of the parameter
// block, +08 its start, +0C its last tick, +10 its target) hits its target with the fixed damage
// of 'summ' every interval while the target lives; a target that is gone is dropped. The eax of
// the original (the result of the last call) is not used by sub_5830B0.
void Skill::sSkillActor::SummonTick(CGObjChar* pChar)
{
    Skill::sHawkAttackData* pSummon = pData->pHawkAttack;
    if (!pSummon)
        BSAssertFail();
    DWORD* pdwTargetID = &pSummon->dwTargetID;
    if (!*pdwTargetID)
        return;
    CGObjChar* pTarget = (CGObjChar*)CGame::FindObjectByID(*pdwTargetID);
    CGObj* pTargetObj = GObj_Cast(pTarget);
    if (!pTarget || !pTargetObj->IsChar() || pTargetObj->IsSiegeStruct()
        || pTargetObj->GetLifeState() != 1)
    {
        *pdwTargetID = 0;
        return;
    }
    const DWORD* pSumm = pData->pSkill->ParamValueAt(SKILLPTR_summ);
    if (GetTickCount() - pSummon->dwLastTick < pSumm[2])
        return;
    pSumm = pData->pSkill->ParamValueAt(SKILLPTR_summ);
    if (GetTickCount() - pSummon->dwStartTick > pSumm[2])
        return;
    pSummon->dwLastTick = GetTickCount();

    CGObj* pObj = GObj_Cast(pChar);
    CGCharSkillBlock* pSkillBlock = &pChar->m_SkillBlock;
    const RefSkill* pSkill = pSkillBlock->FindUsableSkill(pChar->vf347());
    if (!pSkill)
        BSAssertFail();
    const FORMULA_FIXED_DAMAGE* pDamage = 
        (const FORMULA_FIXED_DAMAGE*)pData->pSkill->ParamValueAt(SKILLPTR_summ);
    DWORD dwPhy = (WORD)GetSingleton_CFormulae()->CalcPhyFixedDamage(
        pTarget, pChar, pDamage, pChar->m_SkillBlock.GetSkillMasteryLevel(pSkill));
    pDamage = 
        (const FORMULA_FIXED_DAMAGE*)pData->pSkill->ParamValueAt(SKILLPTR_summ);
    DWORD dwDamage = (WORD)(GetSingleton_CFormulae()->CalcMagFixedDamage(
        pTarget, pChar, pDamage, pChar->m_SkillBlock.GetSkillMasteryLevel(pSkill)) + dwPhy);
    if (!(WORD)dwDamage)
        dwDamage = 1;
    if (pTargetObj->IsMonster())
    {
        DWORD dwRefObjID = pTargetObj->GetRefObjID();
        if (GetSingleton_D6A9B4()->HasRefObj(dwRefObjID) == 1)
        {
            dwRefObjID = pTargetObj->GetRefObjID();
            dwDamage = GetSingleton_D6A9B4()->GetFixedDamage(dwRefObjID);
        }
    }
    pTargetObj->GetCurHP();
    pTarget->TakeDamage((INT_PTR)pChar, (WORD)dwDamage, (WORD)dwDamage, 1, 0);
    pTargetObj->GetCurHP();
    if (pTargetObj->GetLifeState() == 2 || pTargetObj->GetLifeState() == 3)
        dwDamage |= 0x8000;
    CMsg* pMsg = GameMsg_Alloc(0x30D1);
    pMsg->WriteBytes(&pData->dwActionID, 4);
    pMsg->WriteBytes(pdwTargetID, 4);
    pMsg->WriteBytes(&dwDamage, 2);
    CGObj::SendToRegion(pChar, pMsg);
}

// sub_5829D0 (__cdecl): the end of an action (held by the caster or by a target): the link or
// the area buff it spread is taken back, the marks of the parameters on the skill block are
// cleared, HP / MP above the 'chcr' / 'cmcr' share are cut. Always 3.
int Skill::sSkillActor::Finish(CGObjChar* pChar)
{
    Skill::sSkillActorData* pParams = pData;
    Skill::sLinkSkillData* pLink = pParams->pLinkSkill;
    Skill::sParasiteData* pParasite = pParams->pParasite;
    const RefSkill* pSkill = pParams->pSkill;
    CGCharSkillBlock* pSkillBlock = &pChar->m_SkillBlock;
    CGObj* pObj = GObj_Cast(pChar);
    DWORD dwReset = SkillRow(pSkill)->Action_Overlap;

    if (pLink)
    {
        if (pParams->byHolder == Skill::SKILL_HOLDER_TARGET)
        {
            pLink->dwPartnerID = 0;
            pParams->pLinkSkill = NULL;
        }
        else
        {
            dwReset = 0;
            if (pSkill->ParamValueAt(SKILLPTR_hntp))
                pChar->m_RelationMgr.ReleaseRelation(pLink->pRelation);
            if (pLink->dwPartnerID)
            {
                CGObj* pTarget = (CGObj*)CGame::FindObjectByID(pLink->dwPartnerID);
                if (pTarget)
                {
                    if (pTarget->IsSkillObject())
                    {
                        pTarget->SetLifeState(3, 0xFF, 0.0f);
                    }
                    else
                    {
                        Skill::sSkillActor* pBuff = ((CGObjChar*)pTarget)->m_SkillBlock.FindBuff(
                            SkillRow(pSkill)->ID, pLink->dwBuffActionID);
                        if (pBuff)
                        {
                            pBuff->End(1);
                            pBuff->pData->pLinkSkill = NULL;
                        }
                    }
                }
            }
        }
    }
    else if (pParasite)
    {
        std::set<DWORD>& setTarget = pParasite->setTarget;
        if (pParams->byHolder == Skill::SKILL_HOLDER_TARGET)
        {
            setTarget.erase(pObj->m_dwGameID);
            pParams->pParasite = NULL;
        }
        else
        {
            for (std::set<DWORD>::iterator it = setTarget.begin(); it != setTarget.end(); ++it)
            {
                CGObj* pTarget = (CGObj*)CGame::FindObjectByID(*it);
                if (pTarget && pTarget != pObj)
                {
                    Skill::sSkillActor* pBuff = ((CGObjChar*)pTarget)->m_SkillBlock.FindBuff(
                        SkillRow(pSkill)->ID, 0);
                    if (pBuff)
                    {
                        pBuff->End(0);
                        pBuff->pData->pParasite = NULL;
                    }
                }
            }
        }
    }

    BYTE byHolder = pParams->byHolder;
    if (byHolder == Skill::SKILL_HOLDER_CASTER)
    {
        const DWORD* pSkc = pSkill->ParamValueAt(SKILLPTR_skc);
        if (pSkc && *pSkc)
            pSkillBlock->RemoveBreakable(this);
        if (pSkill->ParamValueAt(SKILLPTR_rpkt))
            pSkillBlock->m_pAction1F8 = NULL;
        if (pSkill->ParamValueAt(SKILLPTR_dgmp))
            pSkillBlock->m_pManaShieldBuff = NULL;
    }
    else if (byHolder == Skill::SKILL_HOLDER_TARGET)
    {
        const DWORD* pOvl2 = pSkill->ParamValueAt(SKILLPTR_ovl2);
        if (pOvl2)
            dwReset = *pOvl2;
        if (pSkill->ParamValueAt(SKILLPTR_lnks))
        {
            if (pSkill->ParamValueAt(SKILLPTR_lkdr))
                pSkillBlock->RemoveLink(this);
            else if (pSkill->ParamValueAt(SKILLPTR_lkdh))
                pSkillBlock->RemovePartyLink(this);
            else if (pSkill->ParamValueAt(SKILLPTR_lkdd))
                pSkillBlock->m_pPartySplitBuff = NULL;
            else if (pSkill->ParamValueAt(SKILLPTR_lkag))
                pSkillBlock->m_pLink = NULL;
            else if (pSkill->ParamValueAt(SKILLPTR_abnb))
                pSkillBlock->m_pAbnormalReturnBuff = NULL;
        }
        if (pSkill->ParamValueAt(SKILLPTR_stns))
        {
            pSkillBlock->m_pStoneBuff = NULL;
            if (pObj->IsPC())
                static_cast<CGObjPC*>(pChar)->m_dw22A0 = 0;
        }
    }
    if (pSkill->ParamValueAt(SKILLPTR_dmgr))
        pSkillBlock->m_pDamageReturnBuff2 = NULL;
    DWORD dwValue3C = pData->dwBlockFlags;
    if (dwValue3C)
        pSkillBlock->UpdateFlags(dwValue3C, 0);
    if (dwReset)
        pSkillBlock->SetOverlapBits(dwReset, 1);
    const DWORD* pReal = pSkill->ParamValueAt(SKILLPTR_real);
    if (pReal)
    {
        pSkillBlock->UpdateStatusResist(
            pReal[0], pData->dwActionID, pReal[2], pReal[1], 1);
    }
    if (pSkill->ParamValueAt(SKILLPTR_hide) && !pSkill->ParamValueAt(SKILLPTR_trap))
    {
        pChar->SetBodyMode(0, 0xFF, 0.0f, 0);
        if (pSkill->ParamValueAt(SKILLPTR_GET_STSP))
        {
            pChar->m_Param.Remove(0x17, 6);
            pChar->m_Param.Remove(0x18, 6);
        }
        pSkillBlock->m_pHideBuff = NULL;
    }
    if (pSkill->ParamValueAt(SKILLPTR_dtt))
        pSkillBlock->m_pAction21C = NULL;
    if (pSkill->ParamValueAt(SKILLPTR_dttp) && pData->byHolder == Skill::SKILL_HOLDER_TARGET)
        pSkillBlock->m_pAction220 = NULL;
    const DWORD* pMsch = pSkill->ParamValueAt(SKILLPTR_msch);
    if (pMsch)
    {
        if (*pMsch == 1 || *pMsch == 2)
            ((CGObjPC*)pChar)->EndTransform();
        pSkillBlock->m_pTransformBuff = NULL;
    }
    if ((pSkill->ParamValueAt(SKILLPTR_ao) || pSkill->ParamValueAt(SKILLPTR_pw))
        && pChar->GetMotionState() == 0x0F)
    {
        pChar->SetMotionState(0, 0xFF, 0.0f);
        pSkillBlock->m_pCasting = NULL;
    }
    if (pSkillBlock->m_pCasting == this)
        pSkillBlock->m_pCasting = NULL;
    if (pSkill->ParamValueAt(SKILLPTR_pw))
    {
        pSkillBlock->m_pShieldBuff = NULL;
        pChar->SetMotionState(0, 0xFF, 0.0f);
    }
    if (pSkill->ParamValueAt(SKILLPTR_hitm) && pData->byHolder == Skill::SKILL_HOLDER_TARGET)
        pSkillBlock->m_pHitmBuff = NULL;
    if (pData->pHawkAttack)
        pSkillBlock->m_pSummonAction = NULL;
    if (SkillRow(pSkill)->Basic_Activity == 1 && SkillRow(pSkill)->Param[0] == 3
        && pSkill->ParamValueAt(SKILLPTR_att))
    {
        pSkillBlock->m_pLinkedAction = NULL;
    }
    if (pSkill->ParamValueAt(SKILLPTR_hste))
    {
        pSkillBlock->m_pSpeedBuff = NULL;
    }
    else if (pSkill->ParamValueAt(SKILLPTR_hst2))
    {
        // The other speed buff gets its speed back (parameters 0x17 / 0x18).
        Skill::sSkillActor* pOther = pSkillBlock->m_pSpeedBuff;
        if (pOther)
        {
            if (pOther == this)
            {
                pSkillBlock->m_pSpeedBuff = NULL;
            }
            else
            {
                const RefSkill* pOtherSkill = pOther->pData->pSkill;
                if (pOtherSkill)
                {
                    const DWORD* pHste = pOtherSkill->ParamValueAt(SKILLPTR_hste);
                    if (pHste)
                    {
                        pChar->m_Param.Set(0x17, 2, (DWORD_PTR)pOther,
                                           (float)UnsignedToDouble(*pHste));
                        pChar->m_Param.Set(
                            0x18, 2, (DWORD_PTR)pOther,
                            (float)UnsignedToDouble(
                                *pOther->pData->pSkill->ParamValueAt(SKILLPTR_hste)));
                    }
                    else
                    {
                        LogPrintf(0x2000001, "HST2 Changed param skill error [%d]",
                                  SkillRow(pOtherSkill)->ID);
                    }
                }
                else
                {
                    LogPrintf(0x2000001, "HST2 skill null");
                }
            }
        }
    }
    if (pSkill->ParamValueAt(SKILLPTR_pola))
        pChar->SetModifier(FALSE, (void*)pSkill);
    Skill::sSkillActor* pCasting = pSkillBlock->m_pAction218;
    if (pCasting && SkillRow(pCasting->pData->pSkill)->ID == SkillRow(pSkill)->ID)
        pSkillBlock->m_pAction218 = NULL;
    if (pObj->IsPet() && SkillRow(pSkill)->Target_Required)
    {
        CGObjChar* pOwner = static_cast<CGObjCOS*>(pChar)->m_pOwner;
        if (pOwner)
            pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)this);
    }
    Skill::sSkillPreEngageData* pTargets = pTargetBlock;
    if (pTargets->pTrigger)
    {
        // The listener of the target block: 1, the action ends.
        pTargets->pTrigger->OnTrigger(1, (DWORD_PTR)this);
    }
    bool bVital = false;
    const DWORD* pChcr = pSkill->ParamValueAt(SKILLPTR_chcr);
    if (pChcr)
    {
        int nHP = pObj->GetCurHP();
        int nMaxHP = pObj->GetMaxHP();
        int nLimit = (int)(UnsignedToDouble(*pChcr) / 100.0 * nMaxHP);
        if (nHP > nLimit)
            pChar->SetCurHP(nLimit);
        bVital = true;
    }
    const DWORD* pCmcr = pSkill->ParamValueAt(SKILLPTR_cmcr);
    if (pCmcr)
    {
        int nMP = pObj->GetCurMP();
        int nMaxMP = pObj->GetMaxMP();
        int nLimit = (int)(UnsignedToDouble(*pCmcr) / 100.0 * nMaxMP);
        if (nMP > nLimit)
            pChar->SetCurMP(nLimit);
        pChar->SendVitalChange();
    }
    else if (bVital)
    {
        pChar->SendVitalChange();
    }
    if (pSkill->ParamValueAt(SKILLPTR_hste) || pSkill->ParamValueAt(SKILLPTR_hst2))
        pChar->UpdateSpeed();
    const DWORD* pOvl2 = pSkill->ParamValueAt(SKILLPTR_ovl2);
    if (pOvl2 && *pOvl2)
        pSkillBlock->SetOverlapBits(*pOvl2, 1);
    return 3;
}

// ---------------------------------------------------------------------------------------------
// The handler of the action kind 3 (sub_5830B0, chunk 106b): the buffs and the lasting effects.
// One function in the binary; the stages of event 2 (+0x0C of the action: 0 the end of the
// casting, 1 the start, 2 the tick) are split into the Kind3_* helpers below. Skill::sSkillActor is
// the view of SkillGlobal.h (never declared), so its members are read by offset as in the other
// handlers: +06 the state, +08 the start tick, +0C the stage, +10 a flag, +14 / +18 the target
// and parameter blocks, +1C / +20 the second pair (the attack of a link or a parasite).

namespace
{

// A new action with fresh blocks (the binary writes the same stores at every site; the pool
// allocations keep their order): stage dwStage (+0C), the target block (the skill ID, flags 0,
// +10 / +14 0) and the parameter block (the skill, the costs and +18 cleared).
Skill::sSkillActor* Kind3_NewAction(const RefSkill* pSkill, DWORD dwStage)
{
    Skill::sSkillActor* pNew = Skill::sSkillActor::New();
    pNew->dwStage = dwStage;
    pNew->pTargetBlock = Skill::sSkillPreEngageData::New();
    pNew->pData = Skill::sSkillActorData::New();
    Skill::sSkillPreEngageData* pTargets = pNew->pTargetBlock;
    pTargets->byFlag = 0;
    pTargets->dwMainTargetID = 0;
    pTargets->dwTargetID = 0;
    pTargets->dwSkillID = pSkill->GetID();
    Skill::sSkillActorData* pParams = pNew->pData;
    pParams->pSkill = pSkill;
    pParams->dwHPCost = 0;
    pParams->dwMPCost = 0;
    pParams->byHwanCost = 0;
    return pNew;
}

// The 'reqi' walk of the tick (inlined in sub_5830B0): HasEquippedRequiredItems (ZoeZoeRnd.cpp)
// without the 'reqn' count. The slots 399 / 400 are called on any character (CGObjPC's slots).
BOOL Kind3_HasRequiredItems(CGObjChar* pChar, const RefSkill* pSkill)
{
    WORD wSlot7;
    WORD wWeapon;
    pChar->GetSlot7TypeID(&wSlot7);
    pChar->GetWeaponTypeID(&wWeapon);
    BOOL bMatched = FALSE;
    const DWORD* const* ppReqi = (const DWORD* const*)((const BYTE*)pSkill + SKILLPTR_reqi);
    for (int i = 0; i < 5; ++i)
    {
        const DWORD* pReq = ppReqi[i];
        if (!pReq || bMatched)
            break;
        switch (pReq[0])
        {
        case 1:
        case 2:
        case 3:
        case 9:
        case 10:
        case 11:
            if (pReq[1])
            {
                WORD wArmor;
                pChar->GetArmorTypeID((int)pReq[1], &wArmor);
                if ((DWORD)(wArmor >> 11) == pReq[1] && ((CGObjPC*)pChar)->vf400(pReq[1]))
                    bMatched = TRUE;
            }
            else
            {
                for (int n = 1; n <= 6; ++n)
                {
                    WORD wArmor;
                    pChar->GetArmorTypeID(n, &wArmor);
                    if (pReq[0] != (DWORD)((wArmor >> 7) & 0x0F))
                    {
                        bMatched = FALSE;
                        break;
                    }
                    if (((CGObjPC*)pChar)->vf400(n))
                        bMatched = TRUE;
                }
            }
            break;
        case 4:
            if ((DWORD)(wSlot7 >> 11) == pReq[1] && ((CGObjPC*)pChar)->vf399())
                bMatched = TRUE;
            break;
        case 6:
            if ((DWORD)(wWeapon >> 11) == pReq[1] && pChar->vf372())
                bMatched = TRUE;
            break;
        case 14:
            if (pReq[1] == 1)
            {
                CGItem* pItem = pChar->GetAvatarInventoryItem(4);
                if (pItem && pItem->IsAvatarPeriodValid())
                    bMatched = TRUE;
            }
            break;
        default:
            break;
        }
    }
    return bMatched;
}

// A cost lowered by a parameter of the block: (1 - value / 100) * cost, truncated (fistp in
// chop mode; the low DWORD of the 64-bit result).
inline DWORD Kind3_ReduceCost(const DWORD* pParam, DWORD dwCost)
{
    return (DWORD)(__int64)((1.0 - UnsignedToDouble(pParam[1]) / 100.0)
                            * UnsignedToDouble(dwCost));
}

// Event 2, stage 0 (the end of the casting): the buff goes to its targets. 0 while the casting
// lasts, else 2.
int Kind3_Engage(CGObjChar* pChar, Skill::sSkillActor* pAction, const RefSkill* pSkill)
{
    CGObj* pObj = GObj_Cast(pChar);
    CGCharSkillBlock* pSkillBlock = &pChar->m_SkillBlock;
    const RefSkill* pRow = SkillRow(pSkill);

    if ((DWORD)SkillRow(pAction->pData->pSkill)->Action_CastingTime > 0
        && (pAction->CheckPreEngageCondition(pChar, 0x1C)
            || !pAction->dwActive))
    {
        pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
        pSkillBlock->m_pCasting = NULL;
        return 2;
    }
    if (GetTickCount() - pAction->dwStartTick <= (DWORD)pRow->Action_CastingTime)
        return 0;
    pSkillBlock->m_pCasting = NULL;

    // A buff with a required target: every listed target.
    if (pRow->Target_Required && pAction->pTargetBlock->vecTargets.size() > 0)
    {
        const SKILL_AREA* pEfr1 = (const SKILL_AREA*)pSkill->ParamValueAt(SKILLPTR_efr1);
        if (pEfr1
            && pEfr1->CollectTargets(pChar, pAction->pTargetBlock, pSkill, 2))
        {
            pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
            pSkillBlock->m_pCasting = NULL;
            return 2;
        }
        Skill::sSkillActorData* pParams = pAction->pData;
        pObj->ConsumeHpMp(pParams->dwHPCost, pParams->dwMPCost, 4);
        pAction->pData->dwHPCost = 0;
        pAction->pData->dwMPCost = 0;
        pAction->pData->byHwanCost = 0;
        pSkillBlock->SendResult(1, 0, pAction->pData->dwActionID,
                                (DWORD)pRow->Action_PreparingTime > 0);
        SkillTargetVector& vecTarget = pAction->pTargetBlock->vecTargets;
        for (SkillTargetVector::iterator it = vecTarget.begin(); it != vecTarget.end(); ++it)
        {
            CGObjChar* pTarget = CGame::FindObjectByID(it->dwGameID);
            if (!pTarget)
                continue;
            CGObj* pTargetObj = GObj_Cast(pTarget);
            if (!pTargetObj->IsChar() || !pTarget->m_SkillBlock.CanApplyBuff(pSkill, pChar))
                continue;
            if (GetSingleton_D6A9B4()->HasRefObj(pTargetObj->GetRefObjID()) == 1)
                continue;

            Skill::sSkillActor* pBuff = Kind3_NewAction(pSkill, 1);
            Skill::sSkillActorData* pBuffParams = pBuff->pData;
            pBuffParams->byHolder = Skill::SKILL_HOLDER_TARGET;
            pBuffParams->dwExtraDuration = pAction->pData->dwExtraDuration;
            if (pSkill->ParamValueAt(SKILLPTR_stns))
            {
                pTarget->StopActions(0);
                if (pTargetObj->IsPC())
                    ((CGObjPC*)pTarget)->m_dw22A0 = pObj->m_dwGameID;
            }
            const DWORD* pHlbp = pSkill->ParamValueAt(SKILLPTR_GET_HLBP);
            if (pHlbp)
            {
                const DWORD* pParam = pSkillBlock->FindParam(*pHlbp);
                if (pParam)
                    pBuff->pData->dwDefBonus1 = pParam[1];
            }
            else
            {
                const DWORD* pHlsm = pSkill->ParamValueAt(SKILLPTR_GET_HLSM);
                if (pHlsm)
                {
                    const DWORD* pParam = pSkillBlock->FindParam(*pHlsm);
                    if (pParam)
                        pBuff->pData->dwDefBonus2 = pParam[1];
                }
            }
            if (pSkill->ParamValueAt(SKILLPTR_heal) && !pSkill->ParamValueAt(SKILLPTR_eshp))
            {
                pBuff->pData->pHeal =
                    Skill::sHealData::New();
                pTarget->m_SkillBlock.ApplyHeal(
                    pSkill, pChar, pBuff->pData->pHeal);
            }
            if (pSkill->ParamValueAt(SKILLPTR_hitm) && pTargetObj->IsPC()
                && pTargetObj->GetLifeState() == 1)
            {
                // The filter is a WORD 0 in a DWORD slot (the upper half is a stack leftover).
                CGObjChar* pFound = NULL;
                if (pTarget->FindTarget(pObj->m_dwGameID, &pFound, 0) == 1)
                {
                    pTarget->TakeDamage((INT_PTR)pChar, 0, 0, 1, 0);
                    pBuff->pData->dwCasterID = pObj->m_dwGameID;
                    CGObj* pFoundObj = GObj_Cast(pFound);
                    if (pFoundObj->IsChar() == 1 || pFoundObj->IsStruct())
                    {
                        CGObjRelationMgr* pRelationMgr = &pTarget->m_RelationMgr;
                        pRelationMgr->DetachFirst(0);
                        if (pFound != pTarget && pFoundObj->IsChar() && !pFoundObj->IsPet())
                        {
                            // The index is the 0 IsPet left in eax.
                            CGObjRelation* pRelation = pRelationMgr->GetRelation(0);
                            pRelation->Observe(pFound, 2, 0x140);
                        }
                    }
                }
            }
            if (pSkill->ParamValueAt(SKILLPTR_lnks))
            {
                // The caster keeps a link action to the buff.
                Skill::sSkillActor* pLinkAction = Skill::sSkillActor::New();
                pLinkAction->dwStage = 1;
                pLinkAction->pTargetBlock = Skill::sSkillPreEngageData::New();
                pLinkAction->pData = Skill::sSkillActorData::New();
                Skill::sSkillActorData* pLinkParams = pLinkAction->pData;
                Skill::sLinkSkillData* pLink = Skill::sLinkSkillData::New();
                pLinkParams->pLinkSkill = pLink;
                pLink->dwCasterID = pObj->m_dwGameID;
                pLink->dwPartnerID = pTargetObj->m_dwGameID;
                pLink->dwLinkActionID = pLinkParams->dwActionID;
                pLink->dwBuffActionID = pBuff->pData->dwActionID;
                if (pTargetObj->IsPC())
                {
                    const char* pszName = pTargetObj->GetJobState() == 4
                                              ? pTargetObj->GetCharName()
                                              : pTargetObj->GetNickName();
                    pLink->strName.assign(pszName);
                }
                const DWORD* pHlat = pSkill->ParamValueAt(SKILLPTR_GET_HLAT);
                if (pHlat)
                {
                    const DWORD* pParam = pSkillBlock->FindParam(*pHlat);
                    if (pParam)
                        pBuff->pData->dwStrBonus = pParam[1];
                }
                const DWORD* pHlfs = pSkill->ParamValueAt(SKILLPTR_GET_HLFS);
                if (pHlfs)
                {
                    const DWORD* pParam = pSkillBlock->FindParam(*pHlfs);
                    if (pParam)
                        pBuff->pData->dwIntBonus = pParam[1];
                }
                Skill::sSkillPreEngageData* pLinkTargets =
                    pLinkAction->pTargetBlock;
                pLinkTargets->byFlag = 0;
                pLinkTargets->dwMainTargetID = 0;
                pLinkTargets->dwTargetID = 0;
                pLinkTargets->dwSkillID = pSkill->GetID();
                pLinkParams->pSkill = pSkill;
                pLinkParams->dwHPCost = 0;
                pLinkParams->dwMPCost = 0;
                pLinkParams->byHwanCost = 0;
                pLinkParams->dwExtraDuration = pAction->pData->dwExtraDuration;
                pSkillBlock->AddAction(pLinkAction);
                pBuff->pData->pLinkSkill = pLink;
            }
            if (pSkill->ParamValueAt(SKILLPTR_terd) || pSkill->ParamValueAt(SKILLPTR_thrd))
            {
                // The target takes notice of the caster (a hit of 0).
                if (pTargetObj->IsPC())
                {
                    pTarget->TakeDamage((INT_PTR)pChar, 0, 0, 1, 0);
                }
                else if (pTargetObj->IsCOS())
                {
                    CGObjChar* pOwner = static_cast<CGObjCOS*>(pTargetObj)->GetOwner();
                    if (pOwner)
                        pOwner->TakeDamage((INT_PTR)pChar, 0, 0, 1, 0);
                }
                else
                {
                    SKILL_DAMAGE_EVENT ev;
                    ev.dwSourceID = pObj->m_dwGameID;
                    ev.dwDamage = 0;
                    ev.dwDamage2 = 1;
                    ev.dw0C = 0;
                    ev.dw10 = 0;
                    ev.by14 = 0;
                    pTarget->m_pCmdSource->OnEvent(2, (DWORD_PTR)&ev, 0);
                }
            }
            // 'msch' 2: the caster keeps the buff, the target's ID in the target block +20.
            CGObjChar* pHolder = pTarget;
            const DWORD* pMsch = pSkill->ParamValueAt(SKILLPTR_msch);
            if (pMsch && *pMsch == 2)
            {
                pBuff->pTargetBlock->dwMschValue = pTargetObj->m_dwGameID;
                pHolder = pChar;
            }
            pHolder->m_SkillBlock.AddAction(pBuff);
            if (pHolder == pChar)
                pBuff->pData->byHolder = Skill::SKILL_HOLDER_CASTER;
        }
        return 2;
    }

    // 'efr3': an NPC of table 0x1C is summoned at the caster's world.
    if (pSkill->ParamValueAt(SKILLPTR_efr3))
    {
        CDBRecord* pRecord =
            GetSingleton_CShardDB()->GetTable(0x1C)->CreateRecord();
        pRecord->InitData();
        Skill::sSkillActorData* pParams = pAction->pData;
        pObj->ConsumeHpMp(pParams->dwHPCost, pParams->dwMPCost, 4);
        pAction->pData->dwHPCost = 0;
        pAction->pData->dwMPCost = 0;
        pAction->pData->byHwanCost = 0;
        SKILL_SUMMON_INIT init;
        init.dwSkillID = pSkill->GetID();
        init.pOwner = pChar;
        GOBJ_POSITION pos;
        DWORD dwPlace = *(const DWORD*)pObj->GetWorldID(&pos);
        CGObjChar* pNPC = CGObjFactory::CreateNPC(dwPlace, pRecord, NULL, &init, 1);
        if (!pNPC)
        {
            pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
            pSkillBlock->m_pCasting = NULL;
            return 2;
        }
        pSkillBlock->SendResult(1, 0, pAction->pData->dwActionID, 0);
        if (!pSkill->ParamValueAt(SKILLPTR_lnks))
        {
            pSkillBlock->m_pCasting = NULL;
            return 2;
        }
        Skill::sSkillActor* pLinkAction = Skill::sSkillActor::New();
        pLinkAction->dwStage = 2;
        pLinkAction->pTargetBlock = Skill::sSkillPreEngageData::New();
        pLinkAction->pData = Skill::sSkillActorData::New();
        Skill::sSkillActorData* pLinkParams = pLinkAction->pData;
        Skill::sLinkSkillData* pLink = Skill::sLinkSkillData::New();
        pLinkParams->pLinkSkill = pLink;
        pLink->dwCasterID = pObj->m_dwGameID;
        pLink->dwPartnerID = GObj_Cast(pNPC)->m_dwGameID;
        pLink->dwLinkActionID = pLinkParams->dwActionID;
        pLink->dwBuffActionID = 0;
        pLink->strName.clear();
        Skill::sSkillPreEngageData* pLinkTargets = pLinkAction->pTargetBlock;
        pLinkTargets->byFlag = 0;
        pLinkTargets->dwMainTargetID = 0;
        pLinkTargets->dwTargetID = 0;
        pLinkTargets->dwSkillID = pSkill->GetID();
        pLinkParams->pSkill = pSkill;
        pLinkParams->dwHPCost = 0;
        pLinkParams->dwMPCost = 0;
        pLinkParams->byHwanCost = 0;
        pLinkParams->dwExtraDuration = pAction->pData->dwExtraDuration;
        pSkillBlock->SendLinkData(pSkill, pLink);
        pSkillBlock->AddAction(pLinkAction);
        return 2;
    }

    // An area buff ('efr1', not a passive skill): every target the area holds.
    const SKILL_AREA* pEfr1 = (const SKILL_AREA*)pSkill->ParamValueAt(SKILLPTR_efr1);
    if (pEfr1 && pRow->Basic_Activity != 1)
    {
        if (pEfr1->CollectTargets(pChar, pAction->pTargetBlock, pSkill, 2))
        {
            pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
            pSkillBlock->m_pCasting = NULL;
            return 2;
        }
        Skill::sSkillActorData* pParams = pAction->pData;
        pObj->ConsumeHpMp(pParams->dwHPCost, pParams->dwMPCost, 4);
        pAction->pData->dwHPCost = 0;
        pAction->pData->dwMPCost = 0;
        pAction->pData->byHwanCost = 0;
        pSkillBlock->SendResult(1, 0, pAction->pData->dwActionID, 0);
        SkillTargetVector& vecTarget = pAction->pTargetBlock->vecTargets;
        for (SkillTargetVector::iterator it = vecTarget.begin(); it != vecTarget.end(); ++it)
        {
            CGObjChar* pTarget = CGame::FindObjectByID(it->dwGameID);
            if (!pTarget)
                continue;
            CGCharSkillBlock* pTargetBlock = &pTarget->m_SkillBlock;
            if (!pTargetBlock->CanApplyBuff(pSkill, pChar))
                continue;
            // 'dttp' 1 / 2: only a target in body mode 6 / 7.
            const DWORD* pDttp = pSkill->ParamValueAt(SKILLPTR_dttp);
            if (pDttp)
            {
                if (*pDttp == 1 && GObj_Cast(pTarget)->GetBodyMode() != 6)
                    continue;
                if (*pSkill->ParamValueAt(SKILLPTR_dttp) == 2
                    && GObj_Cast(pTarget)->GetBodyMode() != 7)
                {
                    continue;
                }
            }
            Skill::sSkillActor* pBuff = Kind3_NewAction(pSkill, 1);
            if (pSkill->ParamValueAt(SKILLPTR_heal) && !pSkill->ParamValueAt(SKILLPTR_eshp))
            {
                pBuff->pData->pHeal =
                    Skill::sHealData::New();
                pTargetBlock->ApplyHeal(pSkill, pChar,
                                        pBuff->pData->pHeal);
            }
            if (pTarget != pChar && !pSkill->ParamValueAt(SKILLPTR_hide))
                pBuff->pData->byHolder = Skill::SKILL_HOLDER_TARGET;
            pBuff->pData->dwExtraDuration =
                pAction->pData->dwExtraDuration;
            pTargetBlock->AddAction(pBuff);
        }
        return 2;
    }

    // A buff of the caster: the overlaps must be free.
    const DWORD* pOvl2 = pSkill->ParamValueAt(SKILLPTR_ovl2);
    if ((pOvl2 && pSkillBlock->HasOverlap(*pOvl2))
        || pSkillBlock->HasOverlap(pRow->Action_Overlap))
    {
        pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
        pSkillBlock->m_pCasting = NULL;
        return 2;
    }
    Skill::sSkillActorData* pParams = pAction->pData;
    pObj->ConsumeHpMp(pParams->dwHPCost, pParams->dwMPCost, 4);
    pAction->dwStage = 1;
    pAction->pData->dwHPCost = 0;
    pAction->pData->dwMPCost = 0;
    pAction->pData->byHwanCost = 0;
    pSkillBlock->SendResult(1, 0, pAction->pData->dwActionID, 0);
    Skill::sSkillActor* pBuff = Kind3_NewAction(pSkill, 1);
    pBuff->pData->dwExtraDuration = pAction->pData->dwExtraDuration;
    const DWORD* pEfr2 = pSkill->ParamValueAt(SKILLPTR_efr2);
    if (pEfr2 && !pSkill->ParamValueAt(SKILLPTR_dtt))
    {
        // 'efr2': a parasite around the caster (its range raised by 'MUER' / 'DSER').
        pBuff->wCastState = 0x3000;
        Skill::sParasiteData* pParasite = Skill::sParasiteData::New();
        pBuff->pData->pParasite = pParasite;
        pParasite->dw10 = pObj->m_dwGameID;
        pParasite->dw08 = pSkill->ParamValueAt(SKILLPTR_efr2)[2];
        if (pSkill->ParamValueAt(SKILLPTR_efr2)[5] & 1)
            pParasite->setTarget.insert(pObj->m_dwGameID);
        const DWORD* pMuer = pSkill->ParamValueAt(SKILLPTR_GET_MUER);
        if (pMuer)
        {
            const DWORD* pParam = pSkillBlock->FindParam(*pMuer);
            if (pParam)
                pParasite->dw08 += pParam[1];
        }
        const DWORD* pDser = pSkill->ParamValueAt(SKILLPTR_GET_DSER);
        if (pDser)
        {
            const DWORD* pParam = pSkillBlock->FindParam(*pDser);
            if (pParam)
                pParasite->dw08 += pParam[1];
        }
    }
    pSkillBlock->AddAction(pBuff);
    pSkillBlock->m_pCasting = pBuff;
    return 2;
}

// Event 2, stage 1: the buff starts (the overlaps, EngageSkill, stage 2). 2 when it may not, else
// 0 (the binary leaves the compare result 0 of the battle arena flag in eax either way).
int Kind3_Start(CGObjChar* pChar, Skill::sSkillActor* pAction, const RefSkill* pSkill)
{
    CGCharSkillBlock* pSkillBlock = &pChar->m_SkillBlock;
    const RefSkill* pRow = SkillRow(pSkill);
    pSkillBlock->m_pCasting = NULL;
    if (pSkill->ParamValueAt(SKILLPTR_ao) && pChar->GetMotionState() == 0x0F)
        return 2;
    pAction->dwStartTick = GetTickCount();
    DWORD dwOverlap = pRow->Action_Overlap;
    if (pSkill->ParamValueAt(SKILLPTR_lnks) && pAction->pData->byHolder == Skill::SKILL_HOLDER_CASTER)
    {
        dwOverlap = 0;
        pSkillBlock->SendLinkData(pSkill, pAction->pData->pLinkSkill);
    }
    else
    {
        if (pSkillBlock->HasOverlap(dwOverlap))
            return 2;
        if (pAction->pData->byHolder == Skill::SKILL_HOLDER_TARGET)
        {
            const DWORD* pOvl2 = pSkill->ParamValueAt(SKILLPTR_ovl2);
            if (pOvl2)
                dwOverlap = *pOvl2;
            else if (pSkill->ParamValueAt(SKILLPTR_dttp))
                dwOverlap = 0;
        }
        pSkillBlock->SendBuffData(pAction->pData, pSkill);
    }
    const DWORD* pScls = pSkill->ParamValueAt(SKILLPTR_scls);
    if (pScls && *pScls)
        pSkillBlock->UpdateFlags(*pScls, pAction->pData);
    if (dwOverlap)
        pSkillBlock->SetOverlapBits(dwOverlap, 0);
    const DWORD* pOvl2 = pSkill->ParamValueAt(SKILLPTR_ovl2);
    if (pOvl2 && *pOvl2)
        pSkillBlock->SetOverlapBits(*pOvl2, 0);
    if (!pSkill->ParamValueAt(SKILLPTR_dtt) && pSkill->IsHurting())
    {
        pAction->pTargetBlock2 = Skill::sSkillPreEngageData::New();
        pAction->pData2 = Skill::sSkillActorData::New();
    }
    if (pSkill->ParamValueAt(SKILLPTR_mom))
    {
        pAction->pData->dwMomTick = GetTickCount();
        pAction->pData->dwMomCount = 0;
    }
    EngageSkill(pChar, pAction);
    Skill::sSkillPreEngageData* pTargets = pAction->pTargetBlock;
    pAction->dwStage = 2;
    if (pTargets->pTrigger)
    {
        // The listener of the target block: 0, the action starts.
        pTargets->pTrigger->OnTrigger(0, (DWORD_PTR)pAction);
    }
    if (pSkill->ParamValueAt(SKILLPTR_ao))
        pChar->SetMotionState(0x0F, 0xFF, 0.0f);
    if (pSkill->ParamValueAt(SKILLPTR_pola))
        pChar->SetModifier(TRUE, (void*)pSkill);
    if (!Util_StrCmpNoCase(pRow->Basic_Code.c_str(), "SKILL_BATTLE_ARENA_FLAG_GET_01"))
        pSkillBlock->m_pAction218 = pAction;
    return 0;
}

// The distance of pTo from pFrom across their regions (RegionID::GetOffset, Vector3::Length).
float Kind3_Distance(CGObj* pTo, CGObj* pFrom)
{
    Vector3 vTo = PlaceOf(pTo)->pos;
    Vector3 vFrom = PlaceOf(pFrom)->pos;
    WORD wToRegion;
    WORD wFromRegion;
    const WORD* pToRegion = pTo->GetRegionID(&wToRegion);
    const WORD* pFromRegion = pFrom->GetRegionID(&wFromRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pFromRegion, pToRegion);
    return vOffset.Length();
}

// The parasite tick of a skill without an attack (stage 2, the parameter block's +6C on its
// owner): the set lists the characters holding the buff. A holder of another party, too far or
// in another world loses it (the owner keeps its own); the holder with the lowest HP share
// ('eshp') is healed on a tick. Then the party members of the owner in range that are not in
// the set get the buff.
void Kind3_SpreadParasite(CGObjChar* pChar, Skill::sSkillActor* pAction, const RefSkill* pSkill,
                          Skill::sParasiteData* pParasite, BOOL bTick)
{
    CGObj* pObj = GObj_Cast(pChar);
    std::set<DWORD>& setTarget = pParasite->setTarget;
    float fMinRatio = 0.0f;
    CGObjChar* pMinChar = NULL;
    std::set<DWORD>::iterator it = setTarget.begin();
    while (it != setTarget.end())
    {
        CGObjChar* pHolder = CGame::FindObjectByID(*it);
        if (!pHolder)
        {
            it = setTarget.erase(it);
            continue;
        }
        CGObj* pHolderObj = GObj_Cast(pHolder);
        BOOL bKeep = FALSE;
        if (((CGObjPC*)pChar)->GetPartyID()
            && ((CGObjPC*)pHolder)->GetPartyID() == ((CGObjPC*)pChar)->GetPartyID())
        {
            WORD wHolderRegion;
            WORD wCharRegion;
            const WORD* pHolderRegion = pHolderObj->GetRegionID(&wHolderRegion);
            const WORD* pCharRegion = pObj->GetRegionID(&wCharRegion);
            if (!RegionID::IsNear(pCharRegion, pHolderRegion))
            {
                bKeep = TRUE;
            }
            else
            {
                GOBJ_POSITION posChar;
                GOBJ_POSITION posHolder;
                const DWORD* pCharWorld = (const DWORD*)pObj->GetWorldID(&posChar);
                if (*pCharWorld == *(const DWORD*)pHolderObj->GetWorldID(&posHolder))
                {
                    // fcompp: out of range when the range is below the distance (NaN: in range).
                    if (!(UnsignedToDouble(pParasite->dw08) < Kind3_Distance(pHolderObj, pObj)))
                    {
                        bKeep = TRUE;
                    }
                    else
                    {
                        const DWORD* pOvl2 = pSkill->ParamValueAt(SKILLPTR_ovl2);
                        if (pOvl2)
                            pHolder->m_SkillBlock.SetOverlapBits(*pOvl2, 1);
                    }
                }
            }
        }
        if (!bKeep)
        {
            if (pHolder != pChar)
            {
                Skill::sSkillActor* pBuff = pHolder->m_SkillBlock.FindBuff(pSkill->GetID(), 0);
                if (pBuff)
                    pBuff->End(0);
                ++it;
                continue;
            }
        }
        if (pSkill->ParamValueAt(SKILLPTR_eshp))
        {
            double dHP = (double)pHolderObj->GetCurHP();
            float fRatio = (float)(dHP / (double)pHolderObj->GetMaxHP() * 100.0);
            // fucom / fcom: a NaN share is never taken after the first.
            if (fMinRatio == 0.0f || fRatio < fMinRatio)
            {
                fMinRatio = fRatio;
                pMinChar = pHolder;
            }
        }
        ++it;
    }
    if (bTick && pMinChar)
        pMinChar->m_SkillBlock.ApplyHeal(pSkill, pChar, NULL);

    // No party when the caster is not a player (GetParty).
    CParty* pParty = (CParty*)((CGObjPC*)pChar)->GetParty();
    if (!pParty)
        return;
    for (PartyMemberList::iterator itMember = pParty->m_listMember.begin();
         itMember != pParty->m_listMember.end(); ++itMember)
    {
        CGObjPC* pMember = CGame::FindPCByJID((*itMember)->m_Info.m_dwID);
        if (!pMember || pMember == pChar)
            continue;
        CGObj* pMemberObj = GObj_Cast(pMember);
        if (pMemberObj->GetLifeState() == 2)
            continue;
        if (!pSkill->ParamValueAt(SKILLPTR_efr2))
        {
            LogPrintf(0x2000001, "RefSkill parasite param empty[name:%s-skillid:%d]",
                      pObj->GetCharName(), pSkill->GetID());
            continue;
        }
        if (setTarget.find(pMemberObj->m_dwGameID) != setTarget.end())
            continue;
        WORD wMemberRegion;
        WORD wCharRegion;
        const WORD* pMemberRegion = pMemberObj->GetRegionID(&wMemberRegion);
        const WORD* pCharRegion = pObj->GetRegionID(&wCharRegion);
        if (!RegionID::IsNear(pCharRegion, pMemberRegion))
            continue;
        GOBJ_POSITION posMember;
        GOBJ_POSITION posChar;
        const DWORD* pMemberWorld = (const DWORD*)pMemberObj->GetWorldID(&posMember);
        if (*(const DWORD*)pObj->GetWorldID(&posChar) != *pMemberWorld)
            continue;
        // fcompp, C0: too far when the range is below the distance (NaN too).
        if (!(UnsignedToDouble(pParasite->dw08) >= Kind3_Distance(pMemberObj, pObj)))
            continue;
        CGCharSkillBlock* pMemberBlock = &pMember->m_SkillBlock;
        if (!pMemberBlock->CanApplyBuff(pSkill, pChar))
            continue;
        Skill::sSkillActor* pBuff = Kind3_NewAction(pSkill, 1);
        pBuff->pData->byHolder = Skill::SKILL_HOLDER_TARGET;
        pBuff->pData->pParasite = pParasite;
        if (pSkill->IsHurting())
        {
            pBuff->wCastState = 0x3000;
            pBuff->pTargetBlock2 = Skill::sSkillPreEngageData::New();
            pBuff->pData2 = Skill::sSkillActorData::New();
        }
        pMemberBlock->AddAction(pBuff);
        setTarget.insert(pMemberObj->m_dwGameID);
        const DWORD* pOvl2 = pSkill->ParamValueAt(SKILLPTR_ovl2);
        if (pOvl2)
            pMemberBlock->SetOverlapBits(*pOvl2, 0);
    }
}

// The attack of a link or a parasite on a tick (the second pair of blocks of the action).
void Kind3_SecondAttack(CGObjChar* pChar, Skill::sSkillActor* pAction, const RefSkill* pSkill)
{
    Skill::sSkillPreEngageData* pTargets2 = pAction->pTargetBlock2;
    Skill::sSkillActorData* pParams2 = pAction->pData2;
    pParams2->HitTargets(pChar, pTargets2);
    pChar->m_SkillBlock.SendSkillResult(
        pAction->pData2->pHitResult, pSkill);
    pAction->pData2->ApplyHitResult(pChar, pAction->pTargetBlock2);
}

// Event 2, stage 2: the tick of a running buff. sSkillActor::Finish's 3 when it ends, 3 when a
// shield wall is used up, else 0.
int Kind3_Update(CGObjChar* pChar, Skill::sSkillActor* pAction, const RefSkill* pSkill)
{
    CGObj* pObj = GObj_Cast(pChar);
    CGCharSkillBlock* pSkillBlock = &pChar->m_SkillBlock;
    const RefSkill* pRow = SkillRow(pSkill);
    BOOL bEnd = !pAction->dwActive;
    const DWORD* pReqc = pSkill->ParamValueAt(SKILLPTR_reqc);
    if (pReqc && pAction->pData->byHolder == Skill::SKILL_HOLDER_CASTER && (*(const BYTE*)pReqc & 0x20)
        && !pSkillBlock->IsFlag0Set())
    {
        bEnd = TRUE;
    }

    do
    {
        if (pSkill->ParamValueAt(SKILLPTR_reqi) && pAction->pData->byHolder == Skill::SKILL_HOLDER_CASTER
            && !Kind3_HasRequiredItems(pChar, pSkill)
            && !strstr(pRow->Basic_Code.c_str(), "SKILL_CH_FIRE_SHIELD_"))
        {
            bEnd = TRUE;
            break;
        }
        if (bEnd)
            break;

        // 'stns': the stone passes its damage on (a damage return block of the caster).
        Skill::sStoneData* pStone = pAction->pData->pStone;
        if (pStone)
        {
            BOOL bHit = FALSE;
            if (pStone->dwStartTime)
            {
                if (GetTickCount() - pStone->dwStartTime
                    >= pSkill->ParamValueAt(SKILLPTR_stns)[0])
                {
                    pStone->dwStartTime = 0;
                    bHit = TRUE;
                }
            }
            else if (GetTickCount() - pStone->dwLastTick
                     >= pSkill->ParamValueAt(SKILLPTR_stns)[2])
            {
                bHit = TRUE;
            }
            if (bHit)
            {
                pStone->dwLastTick = GetTickCount();
                Skill::sDamageReturnData* pReturn = Skill::sDamageReturnData::New();
                pReturn->dwTargetID = pObj->m_dwGameID;
                pReturn->dwSkillID = pSkill->GetID();
                pReturn->dwSourceID = 0;
                pReturn->dwDamage = pStone->dwDamage;
                pReturn->listDamage.push_back(pReturn->dwDamage);
                pSkillBlock->AddDamageReturn(pReturn);
            }
        }

        // 'mom': the parameters grow with every interval.
        const DWORD* pMom = pSkill->ParamValueAt(SKILLPTR_mom);
        if (pMom)
        {
            Skill::sSkillActorData* pParams = pAction->pData;
            if (GetTickCount() - pParams->dwMomTick >= pMom[0]
                || !pParams->dwMomCount)
            {
                pAction->pData->dwMomTick = GetTickCount();
                ++pAction->pData->dwMomCount;
                pMom = pSkill->ParamValueAt(SKILLPTR_mom);
                DWORD dwValue = pAction->pData->dwMomCount * pMom[3] * pMom[1];
                float fValue = (float)UnsignedToDouble(dwValue);
                DWORD_PTR dwKey = (DWORD_PTR)pAction;
                pChar->m_Param.Set(0x80, 0, dwKey, fValue);
                pChar->m_Param.Set(0x81, 0, dwKey, fValue);
                pChar->m_Param.Set(0x82, 0, dwKey, fValue);
                pChar->m_Param.Set(0x83, 0, dwKey, fValue);
                pChar->m_Param.Set(5, 1, dwKey, fValue);
                pChar->m_Param.Set(6, 1, dwKey, fValue);
                pChar->m_Param.Set(9, 0, dwKey, fValue);
                pChar->m_Param.Set(9, 1, dwKey, fValue);
                pChar->m_Param.Set(0x0B, 1, dwKey, fValue);
                pChar->m_Param.Set(0x0B, 0, dwKey, fValue);
            }
        }

        // 'hitm' on a player: the buff ends once its source (+28) is gone.
        if (pObj->IsPC() && pSkill->ParamValueAt(SKILLPTR_hitm)
            && pAction->pData->byHolder == Skill::SKILL_HOLDER_TARGET
            && !CGame::FindObjectByID(pAction->pData->dwCasterID))
        {
            pAction->End(0);
        }

        // The heal block: HP / MP every 'puls' interval.
        Skill::sHealData* pHeal = pAction->pData->pHeal;
        if (pHeal)
        {
            BOOL bHeal = TRUE;
            const DWORD* pPuls = pSkill->ParamValueAt(SKILLPTR_puls);
            if (pPuls)
            {
                if (GetTickCount() - pHeal->dw08 < pPuls[0])
                    bHeal = FALSE;
                else
                    pHeal->dw08 = GetTickCount();
            }
            if (bHeal && (pHeal->nHP || pHeal->nMP))
                pChar->Recover(pHeal->nHP, pHeal->nMP, 0x40);
        }

        Skill::sLinkSkillData* pLink = pAction->pData->pLinkSkill;
        Skill::sParasiteData* pParasite = pAction->pData->pParasite;
        if (pLink)
        {
            if (pAction->pData->byHolder != Skill::SKILL_HOLDER_CASTER)
            {
                // The holder's side: the caster (+0C) must still be there.
                if (!CGame::FindObjectByID(pLink->dwCasterID))
                {
                    pLink->dwCasterID = 0;
                    bEnd = TRUE;
                }
                break;
            }
            CGObjChar* pPartner = CGame::FindObjectByID(pLink->dwPartnerID);
            if (!pPartner)
            {
                pLink->dwPartnerID = 0;
                bEnd = TRUE;
                break;
            }
            CGObj* pPartnerObj = GObj_Cast(pPartner);
            if (pPartnerObj->IsChar() && pSkill->IsHurting()
                && !pSkill->ParamValueAt(SKILLPTR_hntp))
            {
                // The caster's side of an attack link: the partner is hit every 'puls'.
                BOOL bTick = TRUE;
                const DWORD* pPuls = pSkill->ParamValueAt(SKILLPTR_puls);
                if (pPuls)
                {
                    if (GetTickCount() - pLink->dwLastPulse >= pPuls[0])
                        pLink->dwLastPulse = GetTickCount();
                    else
                        bTick = FALSE;
                }
                if (pSkill->ParamValueAt(SKILLPTR_hitm) || !bTick)
                    break;
                Skill::sSkillPreEngageData* pTargets2 = pAction->pTargetBlock2;
                SkillTargetVector& vecTarget2 = pTargets2->vecTargets;
                vecTarget2.clear();
                SKILLOBJ_TARGET target;
                target.dwGameID = pPartnerObj->m_dwGameID;
                target.by04 = 0;
                target.by05 = 0x64;
                target.w06 = 0;     // not set in the binary (a stack leftover)
                vecTarget2.push_back(target);
                pAction->pTargetBlock2->byFlag = 0;
                pAction->pTargetBlock2->dwMainTargetID = 0;
                pAction->pTargetBlock2->dwSkillID = pSkill->GetID();
                // BUG(GS-3311): the target ID of the first target block is cleared, not the one
                // of the second block the attack uses.
                pAction->pTargetBlock->dwTargetID = 0;
                Skill::sSkillActorData* pParams2 = pAction->pData2;
                pParams2->pSkill = pSkill;
                pParams2->dwHPCost = 0;
                pParams2->dwMPCost = 0;
                pParams2->byHwanCost = 0;
                Kind3_SecondAttack(pChar, pAction, pSkill);
                break;
            }
            // A plain link: it breaks when the partner leaves the world or the 'lnks' range.
            if (!pSkill->ParamValueAt(SKILLPTR_lnks)[1])
                break;
            GOBJ_POSITION posPartner;
            GOBJ_POSITION posChar;
            const DWORD* pPartnerWorld = (const DWORD*)pPartnerObj->GetWorldID(&posPartner);
            if (*(const DWORD*)pObj->GetWorldID(&posChar) != *pPartnerWorld)
            {
                bEnd = TRUE;
                break;
            }
            Vector3 vOffset;
            RegionID::GetOffset(&vOffset, &PlaceOf(pPartnerObj)->pos, &PlaceOf(pObj)->pos,
                                &PlaceOf(pObj)->wRegionID, &PlaceOf(pPartnerObj)->wRegionID);
            // fcompp: broken when the range is below the length (NaN keeps it).
            if (UnsignedToDouble(pSkill->ParamValueAt(SKILLPTR_lnks)[1]) < vOffset.Length())
                bEnd = TRUE;
            break;
        }
        if (!pParasite)
            break;
        if (pAction->pData->byHolder != Skill::SKILL_HOLDER_CASTER)
        {
            // A holder: the owner (+10) must still be there.
            if (!CGame::FindObjectByID(pParasite->dw10))
                bEnd = TRUE;
            break;
        }
        BOOL bTick = TRUE;
        const DWORD* pPuls = pSkill->ParamValueAt(SKILLPTR_puls);
        if (pPuls)
        {
            if (GetTickCount() - pParasite->dw0C >= pPuls[0])
                pParasite->dw0C = GetTickCount();
            else
                bTick = FALSE;
        }
        if (!pSkill->IsHurting())
        {
            Kind3_SpreadParasite(pChar, pAction, pSkill, pParasite, bTick);
            break;
        }
        if (!bTick)
            break;
        // The owner's attack on the 'efr2' area.
        Skill::sSkillPreEngageData* pTargets2 = pAction->pTargetBlock2;
        if (!pTargets2)
        {
            LogPrintf(0x2000001, "parasite attack data empty[skillid:%d]",
                      pSkill->GetID());
            break;
        }
        pTargets2->vecTargets.clear();
        pTargets2->byFlag = 0;
        pAction->pTargetBlock2->dwMainTargetID = 0;
        pAction->pTargetBlock2->dwSkillID = pSkill->GetID();
        pAction->pTargetBlock2->dwTargetID = 0;
        Skill::sSkillActorData* pParams2 = pAction->pData2;
        pParams2->pSkill = pSkill;
        pParams2->dwHPCost = 0;
        pParams2->dwMPCost = 0;
        pParams2->byHwanCost = 0;
        const SKILL_AREA* pEfr2 = (const SKILL_AREA*)pSkill->ParamValueAt(SKILLPTR_efr2);
        if (pEfr2->CollectTargets(pChar, pAction->pTargetBlock2, pSkill, 0))
        {
            break;
        }
        if (!pAction->pTargetBlock2->vecTargets.size())
            break;
        Kind3_SecondAttack(pChar, pAction, pSkill);
    }
    while (false);

    // The end tests: the time of a timed target block (flags 4 and 8), the duration ('dura'
    // plus +24), the MP of an on / off buff ('onff', checked every interval) or the summon.
    if (!pSkill->ParamValueAt(SKILLPTR_efr3))
    {
        Skill::sSkillPreEngageData* pTargets = pAction->pTargetBlock;
        if ((pTargets->byFlag & 4) && (pTargets->byFlag & 8))
        {
            if (GetTickCount() - pAction->dwStartTick
                > pAction->pTargetBlock->dwDuration)
            {
                return pAction->Finish(pChar);
            }
            if (bEnd)
                return pAction->Finish(pChar);
        }
        else
        {
            if (bEnd)
                return pAction->Finish(pChar);
            const DWORD* pOnff = pSkill->ParamValueAt(SKILLPTR_onff);
            const DWORD* pDura = pSkill->ParamValueAt(SKILLPTR_dura);
            if (!pOnff && pDura)
            {
                if (GetTickCount() - pAction->dwStartTick
                    > pAction->pData->dwExtraDuration + pDura[0])
                {
                    return pAction->Finish(pChar);
                }
            }
            else if (pOnff && !pDura && pAction->pData->byHolder == Skill::SKILL_HOLDER_CASTER)
            {
                Skill::sBuffOnOffData* pOnOff =
                    pAction->pData->pBuffOnOff;
                if (!pOnOff)
                    BSAssertFail();
                pOnOff = pAction->pData->pBuffOnOff;
                if (GetTickCount() - pOnOff->dwLastTick > pOnff[0])
                {
                    int nCost = (int)pOnff[1];
                    if (pObj->GetCurMP() < nCost)
                        return pAction->Finish(pChar);
                    const DWORD* pBdmd = pSkill->ParamValueAt(SKILLPTR_GET_BDMD);
                    if (pBdmd)
                    {
                        const DWORD* pParam = pSkillBlock->FindParam(*pBdmd);
                        if (pParam)
                        {
                            nCost = (int)((1.0 - UnsignedToDouble(pParam[1]) / 100.0)
                                          * (double)nCost);
                        }
                    }
                    pObj->ConsumeHpMp(0, (DWORD)nCost, 4);
                    pAction->pData->pBuffOnOff->dwLastTick =
                        GetTickCount();
                }
            }
            else
            {
                const DWORD* pSumm = pSkill->ParamValueAt(SKILLPTR_summ);
                if (pSumm && GetTickCount() - pAction->dwStartTick > pSumm[0])
                    return pAction->Finish(pChar);
            }
        }
    }
    else if (bEnd)
    {
        return pAction->Finish(pChar);
    }

    // A shield wall without hits left ends the shield (state 3).
    Skill::sProtectionWallData* pWall = pAction->pData->pProtectionWall;
    if (pWall && !pWall->dwHitsLeft)
    {
        DWORD dwOverlap = pRow->Action_Overlap;
        if (pAction->pData->byHolder == Skill::SKILL_HOLDER_TARGET)
        {
            const DWORD* pOvl2 = pSkill->ParamValueAt(SKILLPTR_ovl2);
            if (pOvl2)
                dwOverlap = *pOvl2;
            if (dwOverlap)
                pSkillBlock->SetOverlapBits(dwOverlap, 1);
        }
        else if (!pSkill->ParamValueAt(SKILLPTR_lnks) && dwOverlap)
        {
            pSkillBlock->SetOverlapBits(dwOverlap, 1);
        }
        pSkillBlock->m_pShieldBuff = NULL;
        pChar->SetMotionState(0, 0xFF, 0.0f);
        return 3;
    }
    if (pAction->pData->pHawkAttack)
        pAction->SummonTick(pChar);
    return 0;
}

} // namespace

// sub_5830B0: event 0 checks the request and takes the costs (the casting starts; without
// casting time and 'onff' the buff is applied at once), event 2 runs the stage of the action,
// event 4 writes the skill ID and the time the buff runs to pMsg, event 5 restores a buff of a
// migrated character from pMsg, event 6 ends it; other events are asserted (1). The fourth
// argument is the message of events 4 / 5 (0 from SkillActionHandler).
int __cdecl SkillActionHandler_Kind3(int nEvent, CGObjChar* pChar, Skill::sSkillActor* pAction,
                                     INT_PTR nMsg)
{
    CGObj* pObj = GObj_Cast(pChar);
    CGCharSkillBlock* pSkillBlock = &pChar->m_SkillBlock;
    const RefSkill* pSkill = pAction->pData->pSkill;
    CMsg* pMsg = (CMsg*)nMsg;

    switch (nEvent)
    {
    case 0:
    {
        WORD wError = pAction->CheckPreEngageCondition(pChar,
                                                       pSkill->IsHurting() ? 0x5F : 0x1F);
        if (wError)
        {
            pSkillBlock->SendError(wError);
            return 2;
        }
        const RefSkill* pRow = SkillRow(pSkill);
        pAction->pData->dwHPCost = (WORD)pRow->Consume_HP;
        pAction->pData->dwMPCost = (WORD)pRow->Consume_MP;
        pAction->pData->byHwanCost = pRow->Consume_WHAN;
        // The ratios in x87 (the value times ratio / 100.0, truncated).
        if ((WORD)pRow->Consume_HPRatio > 0)
        {
            DWORD& dwHP = pAction->pData->dwHPCost;
            dwHP += (DWORD)(__int64)((double)pObj->GetCurHP()
                                     * ((double)(WORD)pRow->Consume_HPRatio / 100.0));
        }
        if ((WORD)pRow->Consume_MPRatio > 0)
        {
            DWORD& dwMP = pAction->pData->dwMPCost;
            dwMP += (DWORD)(__int64)((double)pObj->GetCurMP()
                                     * ((double)(WORD)pRow->Consume_MPRatio / 100.0));
        }
        if (pObj->IsPC())
        {
            DWORD& dwMP = pAction->pData->dwMPCost;
            dwMP = (DWORD)(__int64)(pObj->GetParam(0x8D) / 100.0 * UnsignedToDouble(dwMP));
        }
        const DWORD* pWimd = pSkill->ParamValueAt(SKILLPTR_GET_WIMD);
        if (pWimd)
        {
            const DWORD* pParam = pSkillBlock->FindParam(*pWimd);
            if (pParam)
            {
                DWORD& dwMP = pAction->pData->dwMPCost;
                dwMP = Kind3_ReduceCost(pParam, dwMP);
            }
        }
        const DWORD* pBdmd = pSkill->ParamValueAt(SKILLPTR_GET_BDMD);
        if (pBdmd)
        {
            const DWORD* pParam = pSkillBlock->FindParam(*pBdmd);
            if (pParam)
            {
                DWORD& dwMP = pAction->pData->dwMPCost;
                dwMP = Kind3_ReduceCost(pParam, dwMP);
            }
        }
        const DWORD* pHlmd = pSkill->ParamValueAt(SKILLPTR_GET_HLMD);
        if (pHlmd)
        {
            const DWORD* pParam = pSkillBlock->FindParam(*pHlmd);
            if (pParam)
            {
                DWORD& dwMP = pAction->pData->dwMPCost;
                dwMP = Kind3_ReduceCost(pParam, dwMP);
            }
        }
        // +24: the duration bonus ('RPBU' / 'STDU' add a value, else 'DTDR' a share of 'dura').
        const DWORD* pDurBonus = pSkill->ParamValueAt(SKILLPTR_GET_RPBU);
        if (!pDurBonus)
            pDurBonus = pSkill->ParamValueAt(SKILLPTR_GET_STDU);
        if (pDurBonus)
        {
            const DWORD* pParam = pSkillBlock->FindParam(*pDurBonus);
            if (pParam)
                pAction->pData->dwExtraDuration += pParam[1];
        }
        else
        {
            const DWORD* pDtdr = pSkill->ParamValueAt(SKILLPTR_GET_DTDR);
            if (pDtdr)
            {
                const DWORD* pParam = pSkillBlock->FindParam(*pDtdr);
                if (pParam)
                {
                    pAction->pData->dwExtraDuration =
                        (DWORD)(__int64)(UnsignedToDouble(pParam[1]) / 100.0
                                         * UnsignedToDouble(
                                               *pSkill->ParamValueAt(SKILLPTR_dura)));
                }
            }
        }
        if (pSkillBlock->m_pAction2F8 && pObj->IsPC())
        {
            double dChance = pChar->m_Param.GetValue(0xC4);
            int nRoll = rand() % 100;
            if ((double)nRoll < dChance)
            {
                DWORD& dwMP = pAction->pData->dwMPCost;
                double dMP = UnsignedToDouble(dwMP);
                dwMP = (DWORD)(__int64)(dMP - pChar->m_Param.GetValue(0xC5) / 100.0
                                               * UnsignedToDouble(dwMP));
            }
        }
        pAction->wCastState = 0x3000;
        pAction->dwStartTick = GetTickCount();
        pAction->dwStage = 0;
        pSkillBlock->AddAction(pAction);
        if (pObj->IsPC())
            ((CGObjPC*)pChar)->m_Block1F40.StartSkillCoolTime(pSkill);
        pSkillBlock->SendCastStart(pAction->pData, pAction->wCastState,
                                   pAction->pTargetBlock);
        if ((DWORD)pRow->Action_CastingTime > 0 || pSkill->ParamValueAt(SKILLPTR_onff))
        {
            pSkillBlock->m_pCasting = pAction;
            return 0;
        }
    }
    // An event 0 without casting time goes on as event 2.
    case 2:
        switch (pAction->dwStage)
        {
        case 0:
            return Kind3_Engage(pChar, pAction, pSkill);
        case 1:
            return Kind3_Start(pChar, pAction, pSkill);
        case 2:
            return Kind3_Update(pChar, pAction, pSkill);
        default:
            return 0;
        }
    case 4:
        if (pAction->dwStage == 2)
        {
            // The skill ID goes out as a WORD (as the 0 below).
            DWORD dwSkillID = (WORD)pAction->pTargetBlock->dwSkillID;
            pMsg->WriteBytes(&dwSkillID, 2);
            int nElapsed = (int)(GetTickCount() - pAction->dwStartTick);
            if (nElapsed < 0)
                nElapsed = 0;
            pMsg->WriteBytes(&nElapsed, 4);
        }
        else
        {
            DWORD dwZero = 0;
            pMsg->WriteBytes(&dwZero, 2);
        }
        return 1;
    case 5:
        if (!pSkill)
            return 1;
        if (pSkillBlock->HasOverlap(SkillRow(pSkill)->Action_Overlap))
        {
            if (pObj->IsPC())
                ((CGObjPC*)pChar)->Disconnect(4);
            LogPrintf(0x2000001, "SAS_PopMigrationData! CharName:%s", pObj->GetCharName());
            return 1;
        }
        else
        {
            DWORD dwElapsed;
            pMsg->Read(dwElapsed);
            EngageSkill(pChar, pAction);
            pAction->dwStage = 2;
            pAction->dwStartTick = GetTickCount() - dwElapsed;
            pSkillBlock->AddAction(pAction);
            return 1;
        }
    case 6:
        return pAction->Finish(pChar);
    default:
        BSAssertFail();
        return 1;
    }
}

// sub_5857B0: event 0 checks the request and takes the costs (without casting time the hit is
// at once), event 2 the end of the casting (the projectile and its flight time, the 0xB071 hit
// to the region; afterwards 2 once the projectile arrived, else 0), event 6 a cancel; other
// events are asserted (1).
int __cdecl SkillActionHandler_Kind1(int nEvent, CGObjChar* pChar, Skill::sSkillActor* pAction,
                                     INT_PTR /*nZero*/)
{
    CGObj* pObj = GObj_Cast(pChar);
    CGCharSkillBlock* pSkillBlock = &pChar->m_SkillBlock;
    const RefSkill* pSkill;

    if (nEvent == 6)
    {
        pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
        pSkillBlock->m_pCasting = NULL;
        return 2;
    }
    if (nEvent != 0 && nEvent != 2)
    {
        BSAssertFail();
        return 1;
    }

    if (nEvent == 0)
    {
        WORD wError = pAction->CheckPreEngageCondition(pChar, 0xFFFF);
        if (wError)
        {
            pSkillBlock->SendError(wError);
            return 2;
        }
        pSkill = pAction->pData->pSkill;
        const RefSkill* pRow = SkillRow(pSkill);
        pAction->pData->dwHPCost = (WORD)pRow->Consume_HP;
        pAction->pData->dwMPCost = (WORD)pRow->Consume_MP;
        pAction->pData->byHwanCost = pRow->Consume_WHAN;
        if ((WORD)pRow->Consume_HPRatio > 0)
        {
            DWORD& dwHP = pAction->pData->dwHPCost;
            dwHP += pObj->GetCurHP() * (WORD)pRow->Consume_HPRatio / 100;
        }
        if ((WORD)pRow->Consume_MPRatio > 0)
        {
            DWORD& dwMP = pAction->pData->dwMPCost;
            dwMP += pObj->GetCurMP() * (WORD)pRow->Consume_MPRatio / 100;
        }
        if (pObj->IsPC())
        {
            DWORD& dwMP = pAction->pData->dwMPCost;
            dwMP = (DWORD)(__int64)(pObj->GetParam(0x8D) * (double)dwMP / 100.0);
        }
        if (pSkillBlock->m_pAction2F8 && pObj->IsPC())
        {
            double dChance = pChar->m_Param.GetValue(0xC4);
            int nRoll = rand() % 100;
            if ((double)nRoll < dChance)
            {
                DWORD& dwMP = pAction->pData->dwMPCost;
                double dMP = (double)dwMP;
                dwMP = (DWORD)(__int64)(dMP - pChar->m_Param.GetValue(0xC5) / 100.0
                                               * (double)dwMP);
            }
        }
        if (pSkill->ParamValueAt(SKILLPTR_att) && !pRow->Action_CastingTime)
        {
            const SKILL_AREA* pEfr1 = (const SKILL_AREA*)pSkill->ParamValueAt(SKILLPTR_efr1);
            if (pEfr1)
            {
                WORD wAttackError = pEfr1->CollectTargets(pChar, pAction->pTargetBlock,
                                                          pSkill, 0);
                if (wAttackError)
                {
                    pSkillBlock->SendError(wAttackError);
                    return 2;
                }
            }
            const RefSkill* pSecond =
                pAction->pData->pSecondSkill;
            if (pSecond
                && (!pSkill->ParamValueAt(SKILLPTR_tele)
                    || !pSkill->ParamValueAt(SKILLPTR_tel2)
                    || !pSkill->ParamValueAt(SKILLPTR_tel3)))
            {
                const SKILL_AREA* pSecondEfr1 =
                    (const SKILL_AREA*)pSecond->ParamValueAt(SKILLPTR_efr1);
                if (pSecondEfr1)
                {
                    WORD wAttackError = pSecondEfr1->CollectTargets(
                        pChar, pAction->pTargetBlock, pSkill, 1);
                    if (wAttackError)
                    {
                        pSkillBlock->SendError(wAttackError);
                        return 2;
                    }
                }
            }
            pAction->pData->HitTargets(pChar, pAction->pTargetBlock);
            if (pSkill->ParamValueAt(SKILLPTR_cnsm) && pObj->IsPC()
                && !UseAmmunition(pChar, pSkill))
            {
                pSkillBlock->SendError(0x300E);
                return 2;
            }
        }
        pAction->wCastState = 0x3002;
        pAction->dwStartTick = GetTickCount();
        pSkillBlock->AddAction(pAction);
        if (pObj->IsPC())
            ((CGObjPC*)pChar)->m_Block1F40.StartSkillCoolTime(pSkill);
        pSkillBlock->SendCastStart(pAction->pData,
                                                   pAction->wCastState,
                                                   pAction->pTargetBlock);
        if (!pRow->Action_CastingTime)
        {
            EngageSkill(pChar, pAction);
            pSkillBlock->m_pCasting = NULL;
            return 2;
        }
        pAction->dwStage = 0;
        pSkillBlock->m_pCasting = pAction;
    }

    // Event 2 (and an event 0 with casting time).
    pSkill = pAction->pData->pSkill;
    const RefSkill* pRow = SkillRow(pSkill);
    DWORD dwStage = pAction->dwStage;
    if (dwStage)
    {
        if (dwStage == 1)
        {
            const Skill::sBowShotResult* pFlight = pAction->pData->pBowShotResult;
            if (GetTickCount() - pFlight->dwStartTick > pFlight->dwFlightTime)
                return 2;
        }
        return 0;
    }
    if (pAction->CheckPreEngageCondition(pChar, 0x1C))
    {
        pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
        pSkillBlock->m_pCasting = NULL;
        return 2;
    }
    DWORD dwCasting = pRow->Action_CastingTime;
    if (GetTickCount() - pAction->dwStartTick <= dwCasting)
        return 0;
    if ((!pAction->pData->dwTargetDied || dwCasting > 0)
        && pAction->CheckPreEngageCondition(pChar, 8))
    {
        pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
        pSkillBlock->m_pCasting = NULL;
        return 2;
    }
    CGObj* pTarget =
        (CGObj*)CGame::FindObjectByID(pAction->pTargetBlock->dwTargetID);
    if (!pTarget)
    {
        pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
        pSkillBlock->m_pCasting = NULL;
        return 2;
    }
    Skill::sBowShotResult* pFlight = Skill::sBowShotResult::New();
    if (pFlight == (Skill::sBowShotResult*)(DWORD_PTR)0xCDCDCDCD)     // the debug heap fill
        BSAssertFail();
    Vector3 vTo = { PlaceOf(pTarget)->x, PlaceOf(pTarget)->y, PlaceOf(pTarget)->z };
    Vector3 vFrom = { PlaceOf(pObj)->x, PlaceOf(pObj)->y, PlaceOf(pObj)->z };
    WORD wTargetRegion;
    WORD wCharRegion;
    const WORD* pTargetRegion = pTarget->GetRegionID(&wTargetRegion);
    const WORD* pCharRegion = pObj->GetRegionID(&wCharRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pCharRegion, pTargetRegion);
    pFlight->dwStartTick = GetTickCount();
    DWORD dwSpeed = pRow->Action_FlyingSpeed;
    if (dwSpeed > 0)
    {
        pFlight->dwFlightTime =
            (DWORD)(__int64)(vOffset.Length() * 1000.0 / (double)dwSpeed);
    }
    else
    {
        pFlight->dwFlightTime = 0;
    }
    pAction->pData->pBowShotResult = pFlight;
    pAction->dwStage = 1;

    if ((DWORD)pRow->Action_CastingTime > 0)
    {
        CMsg* pMsg = GameMsg_Alloc(0xB071);
        BYTE byOne = 1;
        pMsg->WriteBytes(&byOne, 1);
        pMsg->WriteBytes(&pAction->pData->dwActionID, 4);
        pMsg->WriteBytes(&pAction->pTargetBlock->dwMainTargetID, 4);
        pAction->pData->byResultFlags = 0;
        if (pSkill->ParamValueAt(SKILLPTR_att))
        {
            const SKILL_AREA* pEfr1 = (const SKILL_AREA*)pSkill->ParamValueAt(SKILLPTR_efr1);
            if (pEfr1)
            {
                WORD wAttackError = pEfr1->CollectTargets(pChar, pAction->pTargetBlock,
                                                          pSkill, 0);
                if (wAttackError)
                {
                    pSkillBlock->SendResult(2, wAttackError,
                                          pAction->pData->dwActionID, 0);
                    g_pBSNet->ReleaseMsg(pMsg);
                    pSkillBlock->m_pCasting = NULL;
                    return 2;
                }
            }
            Skill::sSkillActor* pLinked = pSkillBlock->m_pLinkedAction;
            if (pLinked)
            {
                pAction->pData->pSecondSkill =
                    pLinked->pData->pSkill;
            }
            const RefSkill* pSecond =
                pAction->pData->pSecondSkill;
            if (pSecond)
            {
                const SKILL_AREA* pSecondEfr1 =
                    (const SKILL_AREA*)pSecond->ParamValueAt(SKILLPTR_efr1);
                if (pSecondEfr1)
                {
                    WORD wAttackError = pSecondEfr1->CollectTargets(
                        pChar, pAction->pTargetBlock, pSkill, 1);
                    if (wAttackError)
                    {
                        pSkillBlock->SendResult(2, wAttackError,
                                              pAction->pData->dwActionID, 0);
                        pSkillBlock->m_pCasting = NULL;
                        g_pBSNet->ReleaseMsg(pMsg);
                        return 2;
                    }
                }
            }
            pAction->pData->HitTargets(pChar, pAction->pTargetBlock);
            if (pSkill->ParamValueAt(SKILLPTR_cnsm) && pObj->IsPC()
                && !UseAmmunition(pChar, pSkill))
            {
                pSkillBlock->SendResult(2, 0x300E,
                                      pAction->pData->dwActionID, 0);
                pSkillBlock->m_pCasting = NULL;
                g_pBSNet->ReleaseMsg(pMsg);
                return 2;
            }
        }
        pMsg->WriteBytes(&pAction->pData->byResultFlags, 1);
        if (pAction->pData->byResultFlags & 1)
            pAction->pData->pHitResult->Write(pMsg);
        CGObj::SendToRegion(pChar, pMsg);
    }
    if (!pAction->pData->dwTargetDied || (DWORD)pRow->Action_CastingTime > 0)
        EngageSkill(pChar, pAction);
    pSkillBlock->m_pCasting = NULL;
    return 0;
}

// sub_5862E0 (first in eax, action in ebx, character in edi; second, third pushed): the place a
// moving attack ends at: with pTel3 short of the first target by both BC radii, else at the
// first position of the target block; a destination farther than the range (pTel3 / pTel /
// pTel2 +4) is cut to the range. 1 and the place (+0x54 of the parameter block, flag 8 or 2 in
// +0x4C) when the move is allowed, else 0.
int Skill::sSkillActor::CalcMoveDest(const DWORD* pTel, CGObjChar* pChar, const DWORD* pTel2,
                                     const DWORD* pTel3)
{
    CGObj* pObj = GObj_Cast(pChar);
    GOBJ_PLACE place = *PlaceOf(pObj);
    float fRange = 0.0f;
    float fOffset = 0.0f;
    GOBJ_PLACE dest;
    dest.x = 0.0f;
    dest.y = 0.0f;
    dest.z = 0.0f;
    dest.dw00 = 0;
    dest.dw04 = 0;
    dest.wRegionID = 0;
    Skill::sSkillPreEngageData* pTargets = pTargetBlock;
    if (pTel3)
    {
        SkillTargetVector& vec = pTargets->vecTargets;
        if (vec.empty())
            return 0;
        fRange = (float)(double)pTel3[1];
        pData->byResultFlags |= 8;
        CGObj* pTarget = (CGObj*)CGame::FindObjectByID(pTargetBlock->vecTargets[0].dwGameID);
        if (!pTarget || !pTarget->IsChar())
            return 0;
        GOBJ_PLACE target = *PlaceOf(pTarget);
        dest.wRegionID = target.wRegionID;
        dest.x = target.x;
        dest.y = target.y;
        dest.z = target.z;
        int nRadius = pChar->GetBCRadius();
        nRadius += ((CGObjChar*)pTarget)->GetBCRadius();
        fOffset = (float)nRadius;
    }
    else
    {
        std::vector<Skill::SKILL_TARGET_POS>& vecPos = pTargets->vecPos;
        if (vecPos.empty())
            return 0;
        if (pTel)
        {
            fRange = (float)(double)pTel[1];
            pData->byResultFlags |= 8;
        }
        else if (pTel2)
        {
            fRange = (float)(double)pTel2[1];
            pData->byResultFlags |= 2;
        }
        const Skill::SKILL_TARGET_POS& pos = pTargetBlock->vecPos[0];
        dest.wRegionID = pos.wRegionID;
        dest.x = (float)pos.nX;
        dest.y = (float)pos.nY;
        dest.z = (float)pos.nZ;
    }

    WORD wDestRegion = dest.wRegionID;
    Vector3 vFrom = { place.x, place.y, place.z };
    WORD wCharRegion;
    const WORD* pCharRegion = pObj->GetRegionID(&wCharRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &dest.pos, &vFrom, pCharRegion, &wDestRegion);
    float fSquare = vOffset.x * vOffset.x + vOffset.y * vOffset.y + vOffset.z * vOffset.z;
    if (fRange < sqrt(fSquare))
    {
        vOffset.Normalize();
        dest.wRegionID = place.wRegionID;
        vOffset.x *= fRange;
        vOffset.y *= fRange;
        vOffset.z *= fRange;
        dest.x = place.x + vOffset.x;
        dest.y = place.y + vOffset.y;
        dest.z = vOffset.z + place.z;
        RegionID::Normalize(&dest.pos, &dest.wRegionID);
    }
    else if (pTel3)
    {
        vOffset.Normalize();
        vOffset.x *= fOffset;
        vOffset.y = (float)(0.0 * fOffset);
        vOffset.z *= fOffset;
        dest.x -= vOffset.x;
        dest.y -= vOffset.y;
        dest.z -= vOffset.z;
    }

    // The whole places, cell and mesh included (0x58666B / 0x586670: [esp+0x48] and [esp+0x64]
    // after the pushes are the starts of the destination and of the copied place).
    pChar->m_SkillBlock.m_dw1D4 = 1;
    int nPCorCOS = (pObj->IsPC() || pObj->IsCOS()) ? 1 : 0;
    DWORD dwResult = g_pRegionManager->ResolveMove(nPCorCOS, 1, &place, &dest, 0, pObj);
    if (dwResult & 0x10000000)
    {
        pChar->m_SkillBlock.m_dw1D4 = 0;
        return 0;
    }
    Skill::sMoveResult* pPlace = Skill::sMoveResult::New();
    pData->pMoveResult = pPlace;
    pPlace->wRegionID = dest.wRegionID;
    pPlace->nX = (int)dest.x;
    pPlace->nY = (int)dest.y;
    pPlace->nZ = (int)dest.z;
    return 1;
}

// CheckSkillPreEngageCondition (0x586700): event 0 checks the request and takes the costs (an
// attack without casting time hits at once), event 2 the end of the casting (the hit and the
// 0xB071 result to the region), event 6 a cancel; 4 for other events.
int __cdecl CheckSkillPreEngageCondition(int nEvent, CGObjChar* pChar, Skill::sSkillActor* pAction,
                                         INT_PTR /*nZero*/)
{
    CGObj* pObj = GObj_Cast(pChar);
    CGCharSkillBlock* pSkillBlock = &pChar->m_SkillBlock;
    const RefSkill* pSkill;

    if (nEvent == 6)
    {
        pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
        pSkillBlock->m_pCasting = NULL;
        return 2;
    }
    if (nEvent != 0 && nEvent != 2)
        return 4;

    if (nEvent == 0)
    {
        WORD wError = pAction->CheckPreEngageCondition(pChar, 0xFFFF);
        if (wError)
        {
            if (g_bLogDeadSkill)
                LogPrintf(0x3000000, "CheckSkillPreEngageCondition() FALSE [Result:%d]", wError);
            pSkillBlock->SendError(wError);
            return 2;
        }
        pSkill = pAction->pData->pSkill;
        const RefSkill* pRow = SkillRow(pSkill);
        pAction->pData->dwHPCost = (WORD)pRow->Consume_HP;
        pAction->pData->dwMPCost = (WORD)pRow->Consume_MP;
        pAction->pData->byHwanCost = pRow->Consume_WHAN;
        if ((WORD)pRow->Consume_HPRatio > 0)
        {
            DWORD& dwHP = pAction->pData->dwHPCost;
            dwHP += pObj->GetCurHP() * (WORD)pRow->Consume_HPRatio / 100;
        }
        if ((WORD)pRow->Consume_MPRatio > 0)
        {
            DWORD& dwMP = pAction->pData->dwMPCost;
            dwMP += pObj->GetCurMP() * (WORD)pRow->Consume_MPRatio / 100;
        }
        if (pObj->IsPC())
        {
            DWORD& dwMP = pAction->pData->dwMPCost;
            dwMP = (DWORD)(__int64)(pObj->GetParam(0x8D) / 100.0 * (double)dwMP);
        }
        static const int s_anMPReduce[] = { SKILLPTR_GET_WIMD, SKILLPTR_GET_BDMD,
                                            SKILLPTR_GET_HLMD };
        for (int i = 0; i < 3; ++i)
        {
            const DWORD* pID = pSkill->ParamValueAt(s_anMPReduce[i]);
            if (!pID)
                continue;
            const DWORD* pParam = pSkillBlock->FindParam(*pID);
            if (!pParam)
                continue;
            DWORD& dwMP = pAction->pData->dwMPCost;
            dwMP = (DWORD)(__int64)((1.0 - (double)pParam[1] / 100.0) * (double)dwMP);
        }
        if (pSkillBlock->m_pAction2F8 && pObj->IsPC())
        {
            double dChance = pChar->m_Param.GetValue(0xC4);
            int nRoll = rand() % 100;
            if ((double)nRoll < dChance)
            {
                DWORD& dwMP = pAction->pData->dwMPCost;
                double dMP = (double)dwMP;
                dwMP = (DWORD)(__int64)(dMP - pChar->m_Param.GetValue(0xC5) / 100.0
                                               * (double)dwMP);
            }
        }
        if (!pRow->Action_CastingTime)
        {
            const SKILL_AREA* pEfr1 = (const SKILL_AREA*)pSkill->ParamValueAt(SKILLPTR_efr1);
            if (pEfr1
                && pEfr1->CollectTargets(pChar, pAction->pTargetBlock, pSkill, 0))
            {
                return 2;
            }
            const RefSkill* pSecond =
                pAction->pData->pSecondSkill;
            if (pSecond
                && (!pSkill->ParamValueAt(SKILLPTR_tele)
                    || !pSkill->ParamValueAt(SKILLPTR_tel2)
                    || !pSkill->ParamValueAt(SKILLPTR_tel3)))
            {
                const SKILL_AREA* pSecondEfr1 =
                    (const SKILL_AREA*)pSecond->ParamValueAt(SKILLPTR_efr1);
                if (pSecondEfr1)
                {
                    WORD wAttackError = pSecondEfr1->CollectTargets(
                        pChar, pAction->pTargetBlock, pSkill, 1);
                    if (wAttackError)
                    {
                        pSkillBlock->SendError(wAttackError);
                        return 2;
                    }
                }
            }
            pAction->pData->HitTargets(pChar, pAction->pTargetBlock);
            const DWORD* p2EC = pSkill->ParamValueAt(SKILLPTR_tele);
            if ((p2EC || pSkill->ParamValueAt(SKILLPTR_tel2)
                 || pSkill->ParamValueAt(SKILLPTR_tel3))
                && !pAction->CalcMoveDest(p2EC, pChar, pSkill->ParamValueAt(SKILLPTR_tel2),
                                          pSkill->ParamValueAt(SKILLPTR_tel3)))
            {
                return 2;
            }
        }
        pAction->wCastState = 0x3002;
        pAction->dwStartTick = GetTickCount();
        pSkillBlock->AddAction(pAction);
        if (pRow->Action_ReuseDelay && pObj->IsPC())
            ((CGObjPC*)pChar)->m_Block1F40.StartSkillCoolTime(pSkill);
        pSkillBlock->SendCastStart(pAction->pData,
                                                   pAction->wCastState,
                                                   pAction->pTargetBlock);
        if (!pRow->Action_CastingTime)
        {
            EngageSkill(pChar, pAction);
            pSkillBlock->m_pCasting = NULL;
            return 2;
        }
        pAction->dwStage = 0;
        pSkillBlock->m_pCasting = pAction;
    }

    // Event 2 (and an event 0 with casting time): the end of the casting.
    pSkill = pAction->pData->pSkill;
    if ((DWORD)SkillRow(pSkill)->Action_CastingTime > 0)
    {
        if (!pAction->dwActive
            || pAction->CheckPreEngageCondition(pChar, 0x1C))
        {
            pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
            pSkillBlock->m_pCasting = NULL;
            return 2;
        }
    }
    std::vector<DWORD> vecLocal;    // constructed and destroyed only
    pSkill = pAction->pData->pSkill;
    const RefSkill* pRow = SkillRow(pSkill);
    if (pRow->Action_CastingTime
        && GetTickCount() - pAction->dwStartTick <= (DWORD)pRow->Action_CastingTime)
    {
        return 0;
    }
    if ((DWORD)pRow->Action_CastingTime > 0)
    {
        if (pAction->CheckPreEngageCondition(pChar, 8))
        {
            pSkillBlock->SendResult(2, 0, pAction->pData->dwActionID, 0);
            pSkillBlock->m_pCasting = NULL;
            return 2;
        }
        CMsg* pMsg = GameMsg_Alloc(0xB071);
        BYTE byOne = 1;
        pMsg->WriteBytes(&byOne, 1);
        pMsg->WriteBytes(&pAction->pData->dwActionID, 4);
        pAction->pData->byResultFlags = 0;
        const SKILL_AREA* pEfr1 = (const SKILL_AREA*)pSkill->ParamValueAt(SKILLPTR_efr1);
        if (pEfr1
            && pEfr1->CollectTargets(pChar, pAction->pTargetBlock, pSkill, 0))
        {
            pSkillBlock->m_pCasting = NULL;
            g_pBSNet->ReleaseMsg(pMsg);
            return 2;
        }
        Skill::sSkillActor* pLinked = pSkillBlock->m_pLinkedAction;
        if (pLinked)
        {
            pAction->pData->pSecondSkill =
                pLinked->pData->pSkill;
        }
        const RefSkill* pSecond = pAction->pData->pSecondSkill;
        if (pSecond)
        {
            const DWORD* pAreaEfr = pSkill->ParamValueAt(SKILLPTR_efr1);
            const DWORD* pAtt = pSkill->ParamValueAt(SKILLPTR_att);
            if (pAtt && pAtt[4])
                pAreaEfr = pSecond->ParamValueAt(SKILLPTR_efr1);
            if (pAreaEfr && pSkill->IsHurting())
            {
                WORD wAttackError = ((const SKILL_AREA*)pAreaEfr)->CollectTargets(
                    pChar, pAction->pTargetBlock, pSkill, 1);
                if (wAttackError)
                {
                    pSkillBlock->SendResult(2, wAttackError,
                                          pAction->pData->dwActionID, 0);
                    pSkillBlock->m_pCasting = NULL;
                    g_pBSNet->ReleaseMsg(pMsg);
                    return 2;
                }
            }
        }
        pAction->pData->HitTargets(pChar, pAction->pTargetBlock);
        if (pObj->IsPC())
        {
            SkillTargetVector& vec = pAction->pTargetBlock->vecTargets;
            for (SkillTargetVector::iterator it = vec.begin(); it != vec.end(); ++it)
            {
                // A target that left the game is skipped (the original calls through NULL).
                CGObj* pTarget = (CGObj*)CGame::FindObjectByID(it->dwGameID);
                if (!pTarget)
                    continue;
                if (pTarget->IsPC() && pObj->IsPC() && !pSkill->IsHurting())
                    ((CGObjPC*)pChar)->OnAttackPC((CGObjChar*)pTarget, 0);
            }
        }
        const DWORD* p2EC = pSkill->ParamValueAt(SKILLPTR_tele);
        if ((p2EC || pSkill->ParamValueAt(SKILLPTR_tel2)
             || pSkill->ParamValueAt(SKILLPTR_tel3))
            && !pAction->CalcMoveDest(p2EC, pChar, pSkill->ParamValueAt(SKILLPTR_tel2),
                                      pSkill->ParamValueAt(SKILLPTR_tel3)))
        {
            g_pBSNet->ReleaseMsg(pMsg);
            return 2;
        }
        pMsg->WriteBytes(&pAction->pTargetBlock->dwMainTargetID, 4);
        pMsg->WriteBytes(&pAction->pData->byResultFlags, 1);
        if (pAction->pData->byResultFlags & 1)
            pAction->pData->pHitResult->Write(pMsg);
        if (pAction->pData->byResultFlags & 0xA)
            pAction->pData->pMoveResult->Write(pMsg);
        CGObj::SendToRegion(pChar, pMsg);
    }
    else
    {
        pSkillBlock->SendResult(1, 0, pAction->pData->dwActionID, 0);
    }
    if (!pAction->pData->dwTargetDied || (DWORD)pRow->Action_CastingTime > 0)
        EngageSkill(pChar, pAction);
    pSkillBlock->m_pCasting = NULL;
    return 2;
}

// sub_587260
int __cdecl SkillActionHandler_Kind4(int nEvent, CGObjChar* pChar, Skill::sSkillActor* pAction,
                                     INT_PTR /*nZero*/)
{
    switch (nEvent)
    {
    case 3:
        EngageSkill(pChar, pAction);
        pChar->m_SkillBlock.AddAction(pAction);
        return 0;
    case 4:
    case 5:
        return 1;
    case 6:
        pAction->FinishKind4(pChar);
        return 0;
    default:
        BSAssertFail();
        return 1;
    }
}

// sub_587210 (action in ecx, character in edx): eax is the skill when it has no 'real'.
void Skill::sSkillActor::FinishKind4(CGObjChar* pChar)
{
    const RefSkill* pSkill = pData->pSkill;
    if (pSkill->ParamValueAt(SKILLPTR_dmgr))
        pChar->m_SkillBlock.m_pDamageReturnBuff = NULL;
    const DWORD* pReal = pSkill->ParamValueAt(SKILLPTR_real);
    if (pReal)
        pChar->m_SkillBlock.UpdateStatusResist(pReal[0], pData->dwActionID, pReal[2], pReal[1], 1);
}

// sub_5872C0 (manager in eax)
CGObjRelation* CGObjRelationMgr::NewRelation()
{
    CGObjRelation* pRelation = CGObjRelation::Create();
    if (!pRelation)
    {
        BSAssertFail();
        return pRelation;
    }
    pRelation->SetOwner(m_pOwner);
    pRelation->m_dw10 = 1;
    m_set2C.insert(pRelation);
    return pRelation;
}

// sub_5826B0 (manager in eax, relation pushed)
void CGObjRelationMgr::ReleaseRelation(CGObjRelation* pRelation)
{
    if (pRelation->m_dw10 != 1)
    {
        pRelation->Detach(0);
        return;
    }
    ObjObserverSet::iterator it = m_set2C.find(pRelation);
    if (it == m_set2C.end())
    {
        BSAssertFail();
        return;
    }
    pRelation->Detach(0);
    CGObjRelation::Destroy(&pRelation);
    m_set2C.erase(it);
}

// sub_5875D0 (owner in eax, key pushed): the value of the key in the map +4 of the owner, NULL
// without one.


// sub_5855F0 (hit in eax, message in esi)
void Skill::sSingleHitResult::Write(CMsg* pMsg) const
{
    pMsg->WriteBytes(&byKind, 1);
    BYTE byBaseKind = byKind & 0x7F;
    DWORD dwValue = byFlags | (dwDamage << 8);
    if (byBaseKind == 7)
    {
        pMsg->WriteBytes(&dwValue, 4);
        pMsg->WriteBytes(&wShieldLeft, 2);
        pMsg->WriteBytes(&wShield1C, 2);
        return;
    }
    if (!byBaseKind || byBaseKind == 5 || byBaseKind == 4)
    {
        pMsg->WriteBytes(&dwValue, 4);
        pMsg->WriteBytes(&dwStates, 4);
        if (byBaseKind == 4)
        {
            pMsg->WriteBytes(&wRegionID, 2);
            pMsg->WriteBytes(&vPos, 0xC);
            return;
        }
    }
    if (byBaseKind == 5)
    {
        pMsg->WriteBytes(&wRegionID, 2);
        pMsg->WriteBytes(&vPos, 0xC);
    }
}

// sub_5856D0 (target in eax, message in ecx)
void Skill::sTargetHitResult::Write(CMsg* pMsg) const
{
    pMsg->WriteBytes(&dwTargetID, 4);
    for (std::list<sSingleHitResult*>::const_iterator it = listHit.begin(); it != listHit.end();
         ++it)
    {
        (*it)->Write(pMsg);
    }
}

// sub_585730 (result in eax, message in ebx)
void Skill::sHitResult::Write(CMsg* pMsg) const
{
    BYTE byCount = (BYTE)listTarget.size();
    pMsg->WriteBytes(&byHitCount, 1);
    pMsg->WriteBytes(&byCount, 1);
    for (std::list<sTargetHitResult*>::const_iterator it = listTarget.begin();
         it != listTarget.end(); ++it)
    {
        (*it)->Write(pMsg);
    }
}

// sub_5862B0 (place in eax, message in esi): the region and the position (12 bytes).
void Skill::sMoveResult::Write(CMsg* pMsg) const
{
    pMsg->WriteBytes(&wRegionID, 2);
    pMsg->WriteBytes(&nX, 0xC);
}

DWORD g_nSkillParamCount = 1;

DWORD g_dwSkillActionKind = 0;

DWORD g_adwBasicAttackSkillID[32];

DWORD g_dwChFortressWeaponSkillID = 0;

DWORD g_dwEuFortressWeaponSkillID = 0;

DWORD g_dwAutoMobRefObjID = 0;

std::list<RefSkill*> g_listHarmonySkill;

SKILL_ACTION_ID_POOL g_SkillActionIDPool;

SKILL_ACTION_HANDLER g_apfnSkillActionHandler[7] =
{
    CheckSkillPreEngageCondition,       // 0 (0x586700)
    SkillActionHandler_Kind1,           // 1 (0x5857B0)
    NULL,                               // 2
    SkillActionHandler_Kind3,           // 3 (0x5830B0)
    SkillActionHandler_Kind4,           // 4 (0x587260)
    NULL,                               // 5
    NULL,                               // 6
};

// sub_587630
void RefSkill::ParseParams()
{
    // The parameter pointers and the four links (0x37C bytes from +0x230).
    memset(SkillRow(this)->m_apParamValue, 0, SKILLDATA_PTR_SIZE);
    DWORD nCount = 1;
    const DWORD* pPos = (const DWORD*)&SkillRow(this)->Param[1];
    g_nSkillParamCount = 1;
    g_pSkillParamPos = pPos;
    do
    {
        DWORD dwCode = *pPos;
        if (!dwCode)
        {
            ++pPos;
            ++nCount;
        }
        else if (dwCode == 'getv')
        {
            const SKILL_GETV_DEF* pDef = FindGetvDef(pPos[1]);
            if (!pDef)
            {
                // The unknown second value is logged (the binary logs the code 'getv' itself).
                // As below, the unknown code is skipped.
                LogPrintf(0x2000000, "unknown get param!!! [RefSkill ID: %d, ParamValue: %d]",
                          SkillRow(this)->ID, pPos[1]);
                // nullsub_1 (ID, Basic_Name, *g_pSkillParamPos): the debug trace of the original.
                BSAssertFail();
                nCount = g_nSkillParamCount + 1;
                pPos = g_pSkillParamPos + 1;
                continue;
            }
            SkillPtr(this, pDef->wOffset) = pPos + 1;
            nCount += 2;
            pPos += 2;
        }
        else if (dwCode == 'efr')
        {
            // The pointer goes to one of three places by the first value; seven DWORDs.
            ++pPos;
            ++nCount;
            switch (*pPos)
            {
            case 1:
                SkillPtr(this, 0x28C) = pPos;
                break;
            case 2:
                SkillPtr(this, 0x290) = pPos;
                break;
            case 3:
                SkillPtr(this, 0x294) = pPos;
                break;
            }
            nCount += 6;
            pPos += 6;
        }
        else if (dwCode == 'reqi' || dwCode == 'setv')
        {
            // Up to five of each: 'reqi' (three DWORDs) at +0x3A0, 'setv' (four) at +0x388.
            ++pPos;
            ++nCount;
            g_nSkillParamCount = nCount;
            g_pSkillParamPos = pPos;
            const DWORD** ppSlot = FindFreeSlot(this, dwCode == 'reqi' ? 0x3A0 : 0x388);
            if (!ppSlot)
            {
                // nullsub_1 (ID, the first value): the debug trace of the original.
                BSAssertFail();
                return;
            }
            *ppSlot = pPos;
            if (dwCode == 'reqi')
            {
                nCount += 2;
                pPos += 2;
            }
            else
            {
                nCount += 3;
                pPos += 3;
            }
        }
        else if (dwCode == 'ssou')
        {
            // The parse ends at the sound parameter.
            ++pPos;
            g_nSkillParamCount = nCount + 1;
            g_pSkillParamPos = pPos;
            SkillPtr(this, 0x354) = pPos;
            return;
        }
        else
        {
            const SKILL_PARAM_DEF* pDef = FindParamDef(dwCode);
            if (!pDef)
            {
                // The unknown code (one DWORD) is skipped; the original takes the count and the
                // position back from the globals that still hold it and parses it for ever.
                LogPrintf(0x2000000, "unknown skill param!!! [RefSkill ID: %d, ParamValue: %d]",
                          SkillRow(this)->ID, dwCode);
                // nullsub_1 (ID, Basic_Name, g_nSkillParamCount + 1, *g_pSkillParamPos): the
                // debug trace of the original.
                BSAssertFail();
                nCount = g_nSkillParamCount + 1;
                pPos = g_pSkillParamPos + 1;
                continue;
            }
            DWORD* pValue = (DWORD*)(pPos + 1);
            SkillPtr(this, pDef->wOffset) = pValue;
            if (pDef->byKind == SKILLPARAM_FLAGS)
            {
                DWORD dwValue = *pValue;
                if (dwValue == 4 || dwValue == 8 || dwValue == 12)
                {
                    *pValue |= 1;
                    *(DWORD*)SkillPtr(this, pDef->wOffset) |= 2;
                }
                else if (dwValue == 1 || dwValue == 2 || dwValue == 3)
                {
                    *pValue |= 4;
                    *(DWORD*)SkillPtr(this, pDef->wOffset) |= 8;
                }
            }
            nCount += pDef->byCount;
            pPos += pDef->byCount;
        }
        g_pSkillParamPos = pPos;
        g_nSkillParamCount = nCount;
    } while (nCount < 50);
}

// sub_5874D0
float CGObjChar::GetMonsterClassFactor()
{
    CGObj* pObj = GObj_Cast(this);
    float fFactor;
    switch (pObj->GetMonsterType())
    {
    case 0:
        fFactor = 1.0f;
        break;
    case 1:
        fFactor = 1.3f;
        break;
    default:
        LogPrintf(0x2000001, "Unknown Monster Type Detected!!!!!!!!!!");
        fFactor = 1.0f;
        break;
    }
    if (fFactor < (double)0.1f)
        fFactor = 0.1f;
    else if (fFactor >= 10.0f)
        fFactor = 10.0f;
    switch (pObj->GetMonsterClass())
    {
    case 0:
    case 1:
    case 3:
    case 8:
        return fFactor;
    case 4:
    case 5:
    case 6:
        fFactor = (float)(fFactor * 1.5);
        return fFactor;
    case 7:
        fFactor = (float)(fFactor * (double)1.8f);
        return fFactor;
    default:
        return 1.0f;
    }
}

// sub_5873E0
DWORD SkillActionIDPool_Grow(DWORD nCount)
{
    DWORD dwNext = g_SkillActionIDPool.dwNextID;
    for (DWORD dwID = dwNext; dwID < dwNext + nCount; ++dwID)
    {
        if (dwID)
        {
            g_SkillActionIDPool.deqFree.push_back(dwID);
            dwNext = g_SkillActionIDPool.dwNextID;
        }
    }
    g_SkillActionIDPool.dwNextID = dwNext + nCount;
    return g_SkillActionIDPool.dwNextID;
}

// sub_589390
void RefSkill::RegisterHarmony()
{
    if (!SkillRow(this)->Basic_Code.compare("SKILL_OP_HARMONY_A_01"))
        g_listHarmonySkill.push_back(this);
}

// sub_5893E0
void SkillSystem_Initialize()
{
    std::list<RefSkill*> lstGroup;
    memset(g_adwBasicAttackSkillID, 0, sizeof(g_adwBasicAttackSkillID));

    for (CReferenceData::RefSkillMap::iterator it = RefSkills().begin(); it != RefSkills().end();
         ++it)
    {
        RefSkill* pSkill = (RefSkill*)it->second;
        RefSkill* pRow = SkillRow(pSkill);
        if (!pRow->ReqCast_Weapon1 || !pRow->ReqCast_Weapon2)
        {
            LogPrintf(0x2000000, "ReqWeapon Error [RefSkill ID: %d]", pRow->ID);
            BSAssertFail();
        }
        pRow->Action_CastingTime += pRow->Action_PreparingTime;
        pSkill->ParseParams();
        pSkill->RegisterHarmony();
        // 'bu' (+0x318): its second value is 1 .. 140.
        const DWORD* pBu = pSkill->ParamValueAt(0x318);
        if (pBu)
        {
            DWORD dwValue = pBu[2];
            if (!dwValue || dwValue > 0x8C)
                BSAssertFail();
        }
        pRow->m_pChain = NULL;
        pRow->m_pChainedFrom = NULL;
        pRow->m_pNextLevel = NULL;
        pRow->m_pPrevLevel = NULL;
        if (pRow->GroupID)
            lstGroup.push_back(pSkill);
    }

    for (std::list<RefSkill*>::iterator it = lstGroup.begin(); it != lstGroup.end(); ++it)
    {
        RefSkill* pSkill = *it;
        RefSkill* pRow = SkillRow(pSkill);
        for (size_t i = 0; i < sizeof(s_aBasicAttack) / sizeof(s_aBasicAttack[0]); ++i)
        {
            if (!*s_aBasicAttack[i].pdwID
                && !strcmp(pRow->Basic_Code.c_str(), s_aBasicAttack[i].pszCodeName))
            {
                *s_aBasicAttack[i].pdwID = pRow->ID;
            }
        }
        if (pRow->Basic_ChainCode)
        {
            CReferenceData::RefSkillMap& skills = RefSkills();
            CReferenceData::RefSkillMap::iterator itChain = skills.find(pRow->Basic_ChainCode);
            RefSkill* pChain = itChain == skills.end() ? NULL : (RefSkill*)itChain->second;
            pRow->m_pChain = SkillRow(pChain);
            // An unknown chain code gets no back link (the original writes through NULL).
            if (pChain)
                SkillRow(pChain)->m_pChainedFrom = pRow;
        }
        for (std::list<RefSkill*>::iterator itOther = lstGroup.begin();
             itOther != lstGroup.end(); ++itOther)
        {
            RefSkill* pOther = *itOther;
            const RefSkill* pOtherRow = SkillRow(pOther);
            if (pOtherRow->GroupID && pOtherRow->GroupID == pRow->GroupID)
            {
                if (!pRow->m_pNextLevel && pOtherRow->Basic_Level == pRow->Basic_Level + 1)
                {
                    pRow->m_pNextLevel = SkillRow(pOther);
                }
                if (!pRow->m_pPrevLevel && pOtherRow->Basic_Level + 1 == pRow->Basic_Level)
                {
                    pRow->m_pPrevLevel = SkillRow(pOther);
                }
            }
        }
    }
    lstGroup.clear();

    g_SkillActionIDPool.dwGrowCount = 50000;
    SkillActionIDPool_Grow(500000);

    const BYTE* pAutoMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string("MOB_AUTOMOB"));
    if (!pAutoMob && !BSAssertDialog(783, s_szSkillGlobalFile, "pAutoMob"))
        __debugbreak();
    g_dwAutoMobRefObjID = (DWORD)((const RefObjCommon*)pAutoMob)->ID;
}
