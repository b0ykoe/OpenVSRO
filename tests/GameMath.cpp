// GameMath.cpp: the floating point math of the game server, compared between compilers.
//
//     GameMath.exe <result file> [<folder with data\navmesh> [<moves>]]
//
// Runs the real code (the exe is linked from SR_GameServer's objects) on made-up characters and
// positions and writes every result, floats as their bits:
//   params     CParamKeeper: the parameters of a character under equipment, buffs and masteries
//   damage     CFormulae: damage, fixed damage, absorb, experience, level shares
//   position   angles, distances, direction slots, region steps
//   navmesh    with the extracted Data.pk2: random walks over the navigation meshes
//              (CRegionManagerBody::ResolveCell / ResolveMove / CanSee / FindNearestHit)
// tools\compare_math.py compares the files of two builds: the integers (what the players and the
// database see) have to be equal, the floats are reported with their largest difference.
// The random numbers are the test's own (Rnd) or rand() of the static CRT, whose sequence is the
// same in both compilers; no expression calls two functions that draw one (the compilers evaluate
// the operands and arguments in different orders).

#include <windows.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BSLib/BSDebug.h"
#include "NavMesh_new/RegionID.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "SR_GameServer/AITactics.h"
#include "SR_GameServer/Formulae.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GObjMob.h"
#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/GameAI.h"
#include "SR_GameServer/skill/SkillGlobal.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"

extern CFormulae g_Formulae;
extern void GameInit_ParamDefs();

namespace
{

FILE* g_fpOut;

unsigned int g_uRnd = 1;

int Rnd(int nRange)
{
    g_uRnd = g_uRnd * 1664525 + 1013904223;
    return (int)((g_uRnd >> 8) % (unsigned int)nRange);
}

float RndF(float fMin, float fMax)
{
    return fMin + (fMax - fMin) * ((float)Rnd(1 << 20) / (float)(1 << 20));
}

unsigned int Bits(float f)
{
    unsigned int u;
    memcpy(&u, &f, 4);
    return u;
}

void PutInt(int n)
{
    fprintf(g_fpOut, " %d", n);
}

// A monster whose parameters are set by the test.
class CTestMob : public CGObjMob
{
public:
    float   m_afParam[0x180];
    BYTE    m_byLevel;
    BOOL    m_bPC;          // what IsPC answers
    int     m_nMaxHP;
    // The instance record and its reference row, zero but for the type (a monster).
    DWORD   m_adwRecord[0x40];
    DWORD   m_adwRefObj[0x200];

    CTestMob()
    {
        memset(m_adwRecord, 0, sizeof(m_adwRecord));
        memset(m_adwRefObj, 0, sizeof(m_adwRefObj));
        m_pRecord = (CInstanceObj*)m_adwRecord;
        m_pRecord->m_pRefObj = (RefObjCommonRow*)m_adwRefObj;
        m_pRecord->m_pRefObj->TypeID = RefTypeID_Pack(0, 1, 1, 2, 1, 1);
    }
    // On zeroed memory, as the server's object pool gives it.
    static void* operator new(size_t n) { return calloc(1, n); }
    static void operator delete(void* p) { free(p); }

    virtual float GetParam(WORD wParam) { return wParam < 0x180 ? m_afParam[wParam] : 0.0f; }
    virtual BYTE GetLevel() { return m_byLevel; }
    virtual BYTE GetMaxLevel() { return m_byLevel; }
    virtual BOOL IsPC() { return m_bPC; }
    virtual BYTE GetLifeState() { return 1; }
    virtual int GetMaxHP() { return m_nMaxHP; }
    virtual BYTE GetMonsterType() { return 0; }

    void Randomize()
    {
        for (int i = 0; i < 0x180; ++i)
            m_afParam[i] = 0.0f;
        m_byLevel = (BYTE)(1 + Rnd(110));
        m_nMaxHP = 100 + Rnd(2000000);
        m_byRarity = (BYTE)Rnd(9);
        m_afParam[1] = (float)Rnd(1200);                    // STR
        m_afParam[2] = (float)Rnd(1200);                    // INT
        m_afParam[5] = RndF(0.0f, 3000.0f);                 // defences
        m_afParam[6] = RndF(0.0f, 3000.0f);
        m_afParam[7] = RndF(0.0f, 60.0f);                   // absorption rates
        m_afParam[8] = RndF(0.0f, 60.0f);
        m_afParam[9] = RndF(1.0f, 600.0f);                  // parry
        m_afParam[11] = RndF(1.0f, 600.0f);                 // hit
        m_afParam[13] = RndF(1.0f, 4000.0f);                // attack points, minimum / maximum
        m_afParam[14] = m_afParam[13] + RndF(0.0f, 900.0f);
        m_afParam[15] = RndF(1.0f, 6000.0f);
        m_afParam[16] = m_afParam[15] + RndF(0.0f, 900.0f);
        m_afParam[0x80] = m_afParam[0x81] = RndF(0.0f, 90.0f);
        m_afParam[0x82] = m_afParam[0x83] = RndF(0.0f, 90.0f);
        if (!Rnd(4))
            m_afParam[0xB2] = m_afParam[0xB3] = RndF(0.5f, 1.8f);
        if (!Rnd(4))
            m_afParam[0xB4] = m_afParam[0xB5] = RndF(0.5f, 1.8f);
        m_afParam[0xBD] = RndF(0.0f, 1.0f);
        m_afParam[0xBF] = m_afParam[0xC1] = (float)Rnd(500);
        m_afParam[0xBE] = m_afParam[0xBF] + (float)Rnd(500);
        m_afParam[0xC0] = m_afParam[0xC1] + (float)Rnd(500);
        m_afParam[0x103] = RndF(0.0f, 30.0f);
    }
};

void Damage(int nCount)
{
    CTestMob* pA = new CTestMob;
    CTestMob* pB = new CTestMob;
    RefSkill skill;
    RefSkill skillTarget;
    SKILL_ATTACK attack;
    SKILL_ATTACK attackTarget;
    memset(skill.m_apParamValue, 0, sizeof(skill.m_apParamValue));
    memset(skillTarget.m_apParamValue, 0, sizeof(skillTarget.m_apParamValue));
    skill.ParamValueAt(SKILLPTR_att) = (const DWORD*)&attack;
    skillTarget.ParamValueAt(SKILLPTR_att) = (const DWORD*)&attackTarget;
    // Skill parameters of the attacker (percent values): some attacks use one of them.
    static const DWORD s_adwID[] = { 101, 102, 103, 104, 105 };
    static const int s_anOffset[] = { 0x520, 0x4E0, 0x51C, 0x4D4, 0x4EC };
    GOBJ_PARAM_VALUE aValue[_countof(s_adwID)];
    memset(aValue, 0, sizeof(aValue));
    for (int i = 0; i < (int)_countof(s_adwID); ++i)
        pA->m_SkillBlock.m_mapParam[s_adwID[i]] = (DWORD*)&aValue[i];
    for (int i = 0; i < nCount; ++i)
    {
        srand((unsigned int)i + 1);
        pA->Randomize();
        pB->Randomize();
        attack.dwFlags = SKILL_ATTACK_PHYSICAL | SKILL_ATTACK_MAGICAL | Rnd(4);
        attack.dwPercent = 50 + Rnd(400);
        attack.dwMin = Rnd(3000);
        attack.dwMax = attack.dwMin + Rnd(800);
        attackTarget = attack;
        for (int n = 0; n < (int)_countof(s_adwID); ++n)
        {
            skill.ParamValueAt(s_anOffset[n]) = Rnd(4) ? NULL : &s_adwID[n];
            aValue[n].dwValue = Rnd(80);
        }
        BYTE byFlags = (BYTE)(Rnd(16) * 2);
        BYTE byBonus = (BYTE)Rnd(60);
        fprintf(g_fpOut, "dmg %d", i);
        PutInt(g_Formulae.CalcPhyDamage(&skill, pB, byFlags, pA, byBonus, &skillTarget));
        PutInt(g_Formulae.CalcMagDamage(&skill, pB, byFlags, pA, byBonus, &skillTarget));
        FORMULA_DEFENCE defence = { attack.dwFlags, 0, 0, 0 };
        defence.dwDefence = Rnd(900);
        defence.dwDefenceRate = Rnd(50);
        PutInt(g_Formulae.CalcPhyDamageToObject(&skill, pA, pB, byFlags, byBonus, &defence));
        PutInt(g_Formulae.CalcMagDamageToObject(&skill, pA, pB, byFlags, byBonus, &defence));
        FORMULA_FIXED_DAMAGE fixed = { { 0, 0, 0 }, 0, 0 };
        fixed.dwPhysical = 1 + Rnd(9000);
        fixed.dwMagical = 1 + Rnd(9000);
        PutInt(g_Formulae.CalcPhyFixedDamage(pB, pA, &fixed, byBonus));
        PutInt(g_Formulae.CalcMagFixedDamage(pB, pA, &fixed, byBonus));
        DWORD dwPercent = Rnd(101);
        PutInt(g_Formulae.GetMaxHPPercent(pB, &dwPercent));
        int nBase = Rnd(100000);
        PutInt(g_Formulae.CalcLevelReducedValue(NULL, pB, &nBase, pA));
        int nLevels = 1 + Rnd(200);
        int nCount = Rnd(100);
        PutInt((int)g_Formulae.CalcLevelShareRate(pA, nLevels, nCount));
        PutInt(g_Formulae.CalcValueByType(pA, (WORD)(2 + Rnd(15))));
        fprintf(g_fpOut, " f %08x %08x %08x", Bits(g_Formulae.GetAttackRate(pB, pA)),
                Bits(g_Formulae.GetLevelAdvantage(pA, pB)), Bits(g_Formulae.GetExpLevelRate(pA, pB)));
        pA->m_bPC = TRUE;
        fprintf(g_fpOut, " %08x %08x\n", Bits(g_Formulae.GetStrRate(pA)),
                Bits(g_Formulae.GetIntRate(pA)));
        pA->m_bPC = FALSE;
    }
}

// The character parameters: modifiers of the four categories (equipment, buffs, masteries) on a
// parameter and on one linked to it.
void Params(int nCount)
{
    int nDefs = 0;
    while (g_aParamDef[nDefs].wID != 0xFFFF)
        ++nDefs;
    CTestMob* pMob = new CTestMob;
    for (int i = 0; i < nCount; ++i)
    {
        pMob->m_Param.Reset();
        pMob->m_Param.m_pOwner = pMob;
        WORD wID = g_aParamDef[Rnd(nDefs)].wID;
        WORD wLinked = g_aParamDef[Rnd(nDefs)].wID;
        if (wLinked != wID)
            pMob->m_Param.Link(wID, wLinked, 1 + Rnd(3));
        int nModifiers = 1 + Rnd(8);
        for (int n = 0; n < nModifiers; ++n)
        {
            int nKind = Rnd(PARAM_CATEGORY_COUNT);
            float fValue = nKind == PARAM_CATEGORY_BASE ? RndF(0.0f, 5000.0f) : RndF(-30.0f, 60.0f);
            pMob->m_Param.Set(wID, nKind, 100 + n, fValue);
        }
        float fValue = pMob->m_Param.GetValue(wID);
        float fLinked = pMob->m_Param.GetValue(wLinked);
        fprintf(g_fpOut, "par %d %d %d %d f %08x %08x\n", i, (int)wID, (int)fValue, (int)fLinked,
                Bits(fValue), Bits(fLinked));
    }
}

void RandomPlace(CGObj* pObj)
{
    int nZ = 90 + Rnd(3);
    int nX = 130 + Rnd(3);
    pObj->m_WorldContext.m_wRegionID = (WORD)(nZ << 8 | nX);
    pObj->m_WorldContext.m_vPos.x = RndF(0.0f, 1920.0f);
    pObj->m_WorldContext.m_vPos.y = RndF(-200.0f, 900.0f);
    pObj->m_WorldContext.m_vPos.z = RndF(0.0f, 1920.0f);
}

void Position(int nCount)
{
    CTestMob* pA = new CTestMob;
    CTestMob* pB = new CTestMob;
    CGObj* pObjA = GObj_Cast(pA);
    CGObj* pObjB = GObj_Cast(pB);
    static DWORD s_adwAI[sizeof(CGameAI) / 4 + 1];     // the function uses no member
    CGameAI* pAI = (CGameAI*)s_adwAI;
    for (int i = 0; i < nCount; ++i)
    {
        RandomPlace(pObjA);
        RandomPlace(pObjB);
        float fAngle = pObjA->GetAngleTo(&pObjB->m_WorldContext.m_vPos,
                                         pObjB->m_WorldContext.m_wRegionID);
        // The angle as the messages carry it.
        float fDegree = (float)(fAngle * 57.295780181884766);
        int nPacked = (WORD)(int)(fDegree / 360.0 * 65535.0);
        float fDist = pObjA->GetDistance(pObjB);
        Vector3 vDir;
        RegionID::GetOffset(&vDir, &pObjB->m_WorldContext.m_vPos, &pObjA->m_WorldContext.m_vPos,
                            &pObjA->m_WorldContext.m_wRegionID, &pObjB->m_WorldContext.m_wRegionID);
        // One step of a walk: direction x speed x time, then back into the region.
        float fStep = RndF(16.0f, 110.0f) * 0.1f;
        float fLength = vDir.Length();
        Vector3 vNew = pObjA->m_WorldContext.m_vPos;
        WORD wRegion = pObjA->m_WorldContext.m_wRegionID;
        vNew.x += vDir.x / fLength * fStep * 100.0f;
        vNew.z += vDir.z / fLength * fStep * 100.0f;
        RegionID::Normalize(&vNew, &wRegion);
        fprintf(g_fpOut, "pos %d %d %d %d %d %d %d f %08x %08x %08x %08x %08x\n", i, nPacked,
                pAI->GetDirectionIndex(&vDir), (int)fDist, (int)wRegion, (int)vNew.x,
                (int)vNew.z, Bits(fAngle), Bits(fDist), Bits(pObjA->GetPlaceDistance(pObjB)),
                Bits(vNew.x), Bits(vNew.z));
    }
}

void PutPlace(const NavPlace& place)
{
    // dw00 and dw04 are addresses: only whether they are set is compared.
    fprintf(g_fpOut, " %d %d %d %d %d", place.dw00 != 0, (int)place.wRegionID, (int)place.x,
            (int)place.y, (int)place.z);
}

BOOL NavMesh(const char* pszPath, int nMoves)
{
    if (!g_pRegionManager->Load(0, pszPath, 1, 0))
        return FALSE;
    g_pRegionManager->ActivateMeshes(0);
    // Towns and fields of the three countries (region = z index << 8 | x index), with walls.
    static const WORD s_awRegion[] = { 25000, 24744, 23687, 26265, 27244, 26959, 22618, 24483,
                                       26527, 25767 };
    int nLoaded = 0;
    for (int r = 0; r < (int)_countof(s_awRegion); ++r)
    {
        for (int n = 0; n < nMoves / (int)_countof(s_awRegion); ++n)
        {
            if (n % 200 == 0)
                srand(n + 1);
            NavPlace place;
            memset(&place, 0, sizeof(place));
            place.wRegionID = s_awRegion[r];
            if (!g_pRegionManager->LoadRegion(place.wRegionID, false))
            {
                fprintf(g_fpOut, "nav %d no mesh\n", (int)s_awRegion[r]);
                break;
            }
            ++nLoaded;
            place.x = RndF(0.0f, 1920.0f);
            place.y = RndF(-100.0f, 400.0f);
            place.z = RndF(0.0f, 1920.0f);
            BOOL bCell = g_pRegionManager->ResolveCell(&place, NULL);
            fprintf(g_fpOut, "cell %d %d", n, bCell);
            PutPlace(place);
            fprintf(g_fpOut, " f %08x %08x %08x\n", Bits(place.x), Bits(place.y), Bits(place.z));
            if (!bCell)
                continue;
            float fDirX = RndF(-1.0f, 1.0f);
            float fDirZ = RndF(-1.0f, 1.0f);
            // 12 steps in one direction, as a walking character makes them.
            for (int s = 0; s < 12; ++s)
            {
                NavPlace placeNew = place;
                placeNew.x += fDirX * 25.0f;
                placeNew.z += fDirZ * 25.0f;
                int nLimit = 0;
                DWORD dwResult = g_pRegionManager->ResolveMove(0, 0, &place, &placeNew, &nLimit,
                                                               NULL);
                fprintf(g_fpOut, "move %08x", dwResult);
                PutPlace(placeNew);
                fprintf(g_fpOut, " f %08x %08x %08x\n", Bits(placeNew.x), Bits(placeNew.y),
                        Bits(placeNew.z));
                if (dwResult & 0x10000000)
                    break;
                place = placeNew;
            }
            NavPlace placeFrom = place;
            NavPlace placeTo = place;
            placeTo.x += fDirZ * 120.0f;
            placeTo.z -= fDirX * 120.0f;
            if (g_pRegionManager->ResolveCell(&placeTo, NULL))
                fprintf(g_fpOut, "see %d\n", g_pRegionManager->CanSee(&placeFrom, &placeTo, 0));
        }
    }
    fprintf(g_fpOut, "navmesh places %d\n", nLoaded);
    return TRUE;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2 || fopen_s(&g_fpOut, argv[1], "w"))
    {
        printf("GameMath.exe <result file> [<folder with data\\navmesh> [<moves>]]\n");
        return 2;
    }
    // No dialog: an assert ends the program.
    g_dwBSDebugFlags[0] = g_dwBSDebugFlags[1] = 0;
    GameInit_ParamDefs();
    Params(200000);
    Damage(200000);
    Position(200000);
    BOOL bOK = argc < 3 || NavMesh(argv[2], argc > 3 ? atoi(argv[3]) : 20000);
    fclose(g_fpOut);
    printf("GameMath: %s\n", bOK ? "done" : "the navigation data did not load");
    fflush(stdout);
    // Not through the exit handlers: the server's static objects were never initialised.
    TerminateProcess(GetCurrentProcess(), bOK ? 0 : 1);
    return 0;
}
