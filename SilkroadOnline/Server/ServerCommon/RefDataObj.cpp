#include "ServerCommon/RefDataObj.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/StringCheck.h"
#include "ServerCommon/RefDataMisc.h"
#include "ServerCommon/RefDataQuest.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/RefInstanceGenerator.h"

static const char s_szReferenceDataFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\ServerCommon\\ReferenceData.cpp";

// The singleton checks of the readers (dword_8a8944 asserted, then used).
static CReferenceData* RefObj_GetData()
{
    if (!g_pReferenceData)
        BSAssertFail();
    return g_pReferenceData;
}

// ---------------------------------------------------------------------------------------------
// TypeID predicates

BOOL RefObjTID_IsItemEtcType13(const WORD& wTypeID)
{
    return RefTypeID_Is(wTypeID, 0, 3, 1, 13);
}

BOOL RefObj_IsAccessoryType(const WORD& wTypeID)
{
    if (!RefTypeID_Is(wTypeID, 0, 3, 1))
        return FALSE;
    WORD wTID3 = (WORD)((wTypeID >> 7) & 0xF);
    return wTID3 == 5 || wTID3 == 12;
}

BOOL RefObj_IsSiegeGuard_TID4_1(const WORD& wTypeID)
{
    return RefTypeID_Is(wTypeID, 1, 1, 2, 4, 1);
}

BOOL RefObj_IsSiegeGuard_TID4_3(const WORD& wTypeID)
{
    return RefTypeID_Is(wTypeID, 1, 1, 2, 4, 3);
}

BOOL RefObj_IsSiegeGuard_TID4_4(const WORD& wTypeID)
{
    return RefTypeID_Is(wTypeID, 1, 1, 2, 4, 4);
}

BOOL RefObj_IsGuildMercenary(const WORD& wTypeID)
{
    return RefTypeID_Is(wTypeID, 1, 1, 2, 3, 5);
}

// RefTypeID_Is_3_1_13_4 (0x51ae00 area): equipment 3/1/13/4.
static BOOL RefTypeID_Is_3_1_13_4(WORD wTypeID)
{
    return RefTypeID_Is(wTypeID, 0, 3, 1, 13, 4);
}

// ---------------------------------------------------------------------------------------------
// RefObjCommon

RefObjCommon::RefObjCommon()
    : ID(0), OrgObjID(0), TypeID(0), Flags(0), MaxContain(0), pRegion(NULL), Dir(0), OffsetX(0),
      OffsetY(0), OffsetZ(0), Speed1(0), Speed2(0), Scale(0), BCHeight(0), BCRadius(0), Link(0),
      pTeleport(NULL)
{
    for (int i = 0; i < 4; ++i)
    {
        ReqLevel[i].Type = 0;
        ReqLevel[i].Level = 0;
    }
}

int RefObjCommon::Read(CRefRow& row, int)
{
    if (!row.Service())
        return 0;
    row >> ID >> CodeName128 >> ObjName128 >> OrgObjCodeName128;
    if (!_stricmp(OrgObjCodeName128.c_str(), "xxx"))
        OrgObjCodeName128.clear();
    row.Skip();                                 // NameStrID128
    row >> DescStrID128;
    if (!_stricmp(DescStrID128.c_str(), "xxx"))
        DescStrID128.clear();

    BYTE btCash, btBionic, btTID1, btTID2, btTID3, btTID4;
    row >> btCash >> btBionic >> btTID1 >> btTID2 >> btTID3 >> btTID4;
    TypeID = RefTypeID_Pack(btCash, btBionic, btTID1, btTID2, btTID3, btTID4);

    DWORD dwDecayTime;
    row >> dwDecayTime;
    DecayTime = (float)((double)dwDecayTime / 1000.0);
    row >> Country >> Rarity;

    BYTE btCanTrade, btCanSell, btCanBuy, btCanBorrow, btCanDrop, btCanPick, btCanRepair;
    BYTE btCanRevive, btCanUse, btCanThrow;
    row >> btCanTrade >> btCanSell >> btCanBuy >> btCanBorrow >> btCanDrop >> btCanPick
        >> btCanRepair >> btCanRevive >> btCanUse >> btCanThrow;
    if (!btCanTrade && btCanDrop == 1)
        btCanDrop = 0;
    Flags = (btCanTrade != 0 ? REFOBJ_CAN_TRADE : 0) | (btCanSell != 0 ? REFOBJ_CAN_SELL : 0);
    if ((char)btCanBorrow < 0)
        Flags |= REFOBJ_CAN_BORROW_80;
    if (btCanBorrow & 0x40)
        Flags |= REFOBJ_CAN_BORROW_40;
    Flags |= (btCanPick != 0 ? REFOBJ_CAN_PICK : 0) | (btCanRepair != 0 ? REFOBJ_CAN_REPAIR : 0)
        | (btCanRevive != 0 ? REFOBJ_CAN_REVIVE : 0) | (btCanUse != 0 ? REFOBJ_CAN_USE : 0)
        | (btCanThrow != 0 ? REFOBJ_CAN_THROW : 0)
        | (16 * (btCanDrop & 1 | ((btCanDrop & 2) << 9)));

    row >> Price >> CostRepair >> CostRevive >> CostBorrow >> KeepingFee >> SellPrice;
    for (int i = 0; i < 4; ++i)
        row >> ReqLevel[i].Type >> ReqLevel[i].Level;
    if (btTID1 != 3 || btTID2 != 3 || btTID3 != 13 || btTID4 != 13)
    {
        for (int i = 0; i < 4; ++i)
        {
            for (int j = i + 1; j < 4; ++j)
            {
                if (ReqLevel[i].Type != -1 && ReqLevel[j].Type != -1
                    && ReqLevel[i].Type == ReqLevel[j].Type)
                {
                    LogPrintf(0x2000001,
                              "ReqLevelType[%d] == ReqLevelType[%d] are same value!, "
                              "RefObjCommonID[%d]", i, j, ID);
                    BSAssertFail();
                }
            }
        }
    }

    row >> MaxContain;
    WORD wRegionID;
    row >> wRegionID;
    pRegion = NULL;
    if (wRegionID)
    {
        CReferenceData* pData = RefObj_GetData();
        CReferenceData::RefRegionMap::iterator it = pData->m_mapRegion.find(wRegionID);
        if (it != pData->m_mapRegion.end())
            pRegion = it->second;
    }
    row >> Dir >> OffsetX >> OffsetY >> OffsetZ >> Speed1 >> Speed2 >> Scale >> BCHeight
        >> BCRadius >> EventID;
    for (int i = 0; i < 5; ++i)
        row >> AssocFile[i];

    GP = 0;
    std::string strTag("GP:");
    std::string strFile(AssocFile[3]);
    if (_stricmp(strFile.c_str(), "xxx"))
    {
        std::string::size_type nPos = strFile.find(strTag.c_str(), 0, strTag.size());
        if (nPos != std::string::npos)
            GP = atoi(strFile.substr(nPos + strTag.size()).c_str());
    }
    row >> Link;
    return ID;
}

void RefObjCommon::CopyFrom(const RefObjCommon& src)
{
    ID = src.ID;
    OrgObjID = src.OrgObjID;
    CodeName128 = src.CodeName128;
    ObjName128 = src.ObjName128;
    OrgObjCodeName128 = src.OrgObjCodeName128;
    DescStrID128 = src.DescStrID128;
    TypeID = src.TypeID;
    DecayTime = src.DecayTime;
    Country = src.Country;
    Rarity = src.Rarity;
    Flags = src.Flags;
    if (this != &src)
        TeleportFlags = src.TeleportFlags;
    Price = src.Price;
    CostBorrow = src.CostBorrow;
    CostRepair = src.CostRepair;
    CostRevive = src.CostRevive;
    KeepingFee = src.KeepingFee;
    SellPrice = src.SellPrice;
    for (int i = 0; i < 4; ++i)
        ReqLevel[i] = src.ReqLevel[i];
    MaxContain = src.MaxContain;
    pRegion = src.pRegion;
    Dir = src.Dir;
    OffsetX = src.OffsetX;
    OffsetY = src.OffsetY;
    OffsetZ = src.OffsetZ;
    Speed1 = src.Speed1;
    Speed2 = src.Speed2;
    Scale = src.Scale;
    BCHeight = src.BCHeight;
    BCRadius = src.BCRadius;
    EventID = src.EventID;
    for (int i = 0; i < 5; ++i)
        AssocFile[i] = src.AssocFile[i];
    GP = src.GP;
    Link = src.Link;
    SpecialFlag1 = src.SpecialFlag1;
    SpecialFlag2 = src.SpecialFlag2;
}

// ---------------------------------------------------------------------------------------------
// RefObjItem

RefObjItemLinkTables::~RefObjItemLinkTables()
{
    // RefObjItem_ClearDataStreams: the A / P maps only refer to the objects of mapAll.
    mapA.clear();
    mapP.clear();
    for (DataStreamMap::iterator it = mapAll.begin(); it != mapAll.end(); ++it)
    {
        if (it->second)
            delete it->second;
    }
    mapAll.clear();
}

RefObjItem::RefObjItem()
    : CoolTimeID(0), CoolTime(0), pLinkTables(NULL), MaxMagicOptCount(0), ChildItemCount(0)
{
    memset(&Dur, 0, (BYTE*)&Quivered - (BYTE*)&Dur);
    memset(&PAttackMin, 0, (BYTE*)&Params[0] - (BYTE*)&PAttackMin);
}

RefObjItem::~RefObjItem()
{
    if (pLinkTables)
    {
        delete pLinkTables;
        pLinkTables = NULL;
    }
}

// L and U; the increment column when bInc, 0 otherwise; the bounds / 1000 when bPermill.
void CRefRow::ReadRange(RefObjItemRange& r, BOOL bInc, BOOL bPermill)
{
    *this >> r.L >> r.U;
    if (bPermill)
    {
        r.L = (float)(r.L / 1000.0);
        r.U = (float)(r.U / 1000.0);
    }
    if (bInc)
        *this >> r.Inc;
    else
        r.Inc = 0.0f;
}

// A "cooltime:<id>" parameter (lower case, the ID decimal or "0x" hex): CoolTimeID = the ID,
// CoolTime = the Param; FALSE (assert + log) when there is no ':', the hex value cannot be read
// or errno reports EINVAL / ERANGE (errno is not cleared before).
BOOL RefObjItem::ReadCoolTime(const std::string& strDesc, const RefParam& param)
{
    std::string::size_type nColon = strDesc.find(":");
    if (nColon != std::string::npos)
    {
        std::string strValue = strDesc.substr(nColon + 1, strDesc.size() - (nColon + 1));
        int nValue = 0;
        BOOL bRead = TRUE;
        if (strValue.find("0x") != std::string::npos)
            bRead = sscanf_s(strValue.c_str(), "%x", &nValue) > 0;
        else
            nValue = atoi(strValue.c_str());
        if (bRead && errno != EINVAL && errno != ERANGE)
        {
            this->CoolTimeID = nValue;
            this->CoolTime = param.Param;
            return TRUE;
        }
    }
    BSAssertFail();
    LogPrintf(0x2000000, "invalid parameter has been assigned for item cooltime: %s, %s",
              this->CodeName128.c_str(), param.Desc.c_str());
    return FALSE;
}

// The skill of an item skill / fortress item: Params[0].Desc is the skill code name (as
// written), its ID goes into Params[0].Param. An empty name or an unknown skill only shows a
// message box.
void RefObjItem::BindSkill(const char* pszNotSet, const char* pszUnknown)
{
    std::string strSkill = this->Params[0].Desc;
    if (strSkill.empty())
    {
        BSMessageBoxPrintf(pszNotSet, this->CodeName128.c_str());
        return;
    }
    CReferenceData::RefSkillByCodeNameMap& map = RefObj_GetData()->m_mapSkillByCodeName;
    CReferenceData::RefSkillByCodeNameMap::iterator it = map.find(strSkill);
    if (it == map.end() || !it->second)
    {
        BSMessageBoxPrintf(pszUnknown, strSkill.c_str());
        return;
    }
    this->Params[0].Param = it->second->ID;
}

// FixedTermCosItem: 1, the comma separated slot values of Params[1].Desc, 0xFF. A value 0 ends
// the list with a message box.
void RefObjItem::ReadFixedTermSlots()
{
    const std::string& strDesc = this->Params[1].Desc;
    m_setSlot.insert((BYTE)1);
    std::string::size_type nPos = 0;
    for (;;)
    {
        std::string::size_type nComma = strDesc.find(",", nPos);
        if (nComma == std::string::npos && strDesc.size() <= nPos)
            break;
        // The length passed is the position of the comma, not the length of the value; atoi
        // stops at the comma anyway.
        BYTE btSlot = (BYTE)atoi(strDesc.substr(nPos, nComma).c_str());
        if (!btSlot)
        {
            BSMessageBoxPrintf("FreeParam2_Desc is error, at FixedTermCosItem");
            break;
        }
        m_setSlot.insert(btSlot);
        if (nComma == std::string::npos)
            break;
        nPos = nComma + 1;
    }
    m_setSlot.insert((BYTE)0xFF);
}

int RefObjItem::Read(CRefRow& row, int nReserved)
{
    int nID = RefObjCommon::Read(row, nReserved);
    if (Country == 2)
    {
        // The original box text: a long Korean note about country specific drop items.
        BSMessageBoxPrintf(
                           "[**\xbe\xcb\xb8\xb2**] \xc0\xcc\xbd\xbd\xb6\xf7 \xb1\xb9\xb0\xa1\xbf\xeb \xbe\xc6"
                           "\xc0\xcc\xc5\xdb\xc0\xcc \xc0\xd4\xb7\xc2\xb5\xc7\xbe\xfa\xbd\xc0\xb4\xcf\xb4\xd9!!!"
                           "!!!! \xc7\xf6\xc0\xe7 \xc0\xcc\xbd\xbd\xb6\xf7 \xb1\xb9\xb0\xa1\xbf\xeb \xbe\xc6\xc0"
                           "\xcc\xc5\xdb \xb5\xe5\xb6\xf8\xc0\xba \xba\xd2\xb0\xa1\xb4\xc9\xc7\xcf\xb5\xb5\xb7"
                           "\xcf \xb8\xb7\xbe\xc6\xb3\xf5\xc0\xba \xbb\xf3\xc8\xb2\xc0\xd4\xb4\xcf\xb4\xd9.\t\t"
                           "\t\t\t\t\t\xc0\xcc\xbd\xbd\xb6\xf7 \xb1\xb9\xb0\xa1 \xbe\xc6\xc0\xcc\xc5\xdb\xc0\xcc"
                           " \xb5\xe5\xb6\xf8 \xc5\xd7\xc0\xcc\xba\xed\xbf\xa1 Assign \xb5\xc7\xbe\xee\xc0\xd6"
                           "\xb4\xd9\xb8\xe9 \xc0\xfc\xb1\xb9\xb0\xa1 \xb5\xe5\xb6\xf8 \xbe\xc6\xc0\xcc\xc5\xdb"
                           "\xbf\xa1 \xb4\xeb\xc7\xd1 \xbc\xad\xc6\xf7\xc6\xae \xc4\xda\xb5\xe5\xb0\xa1 \xb5\xe9"
                           "\xbe\xee\xb0\xa1\xbe\xdf\xc7\xd5\xb4\xcf\xb4\xd9.\t\t\t\t\t\t\t\t\t\t\t\xb0\xfc\xb7"
                           "\xc3 Define\xc0\xba [DROP_SUPPORT_COUNTRY_ALL]\xb7\xce \xc0\xdb\xbe\xf7\xb5\xc7\xbe"
                           "\xee \xc0\xd6\xc0\xb8\xb8\xe7 \xc0\xcc\xbd\xbd\xb6\xf7 \xbe\xc6\xc0\xcc\xc5\xdb\xc0"
                           "\xcc \xb5\xe5\xb6\xf8 Assign \xb5\xc7\xbe\xee\xc0\xd6\xb4\xc2 \xbd\xc3\xc1\xa1\xba"
                           "\xce\xc5\xcd \xc7\xca\xbc\xf6\xb7\xce \xc0\xfb\xbf\xeb\xb5\xc7\xbe\xee\xbe\xdf \xc7"
                           "\xd5\xb4\xcf\xb4\xd9.\t\t\t\t\t\t\xc0\xcc Define \xc0\xfb\xbf\xeb\xc0\xfc \xb5\xe5"
                           "\xb6\xf8 \xc5\xd7\xc0\xcc\xba\xed\xbf\xa1 \xc0\xcc\xbd\xbd\xb6\xf7 \xb1\xb9\xb0\xa1"
                           "\xb7\xce \xbc\xb3\xc1\xa4\xb5\xc8 \xbe\xc6\xc0\xcc\xc5\xdb\xc0\xcc \xc0\xd4\xb7\xc2"
                           "\xb5\xc7\xb8\xe9 \xbe\xc8\xb5\xc8\xb4\xd9\xb4\xc2\xb0\xcd\xc0\xbb \xb2\xc0!!!!! \xbf"
                           "\xb0\xb5\xce \xc7\xd8\xc1\xd6\xbc\xbc\xbf\xe4~\t\t\t\t\t\t\t\t\t\t\t\t\xc0\xcc\xc7"
                           "\xd8\xb0\xa1 \xbe\xee\xb7\xc6\xb4\xd9\xb8\xe9 \xb4\xe3\xb4\xe7\xc0\xda\xc0\xce \xb1"
                           "\xe8\xc1\xd8\xbc\xf6, \xb1\xe8\xc5\xc2\xc7\xf9\xb4\xd4\xbf\xa1\xb0\xd4 \xb9\xae\xc0"
                           "\xc7 \xc7\xd8\xc1\xd6\xbd\xc3\xb1\xe6 \xb9\xd9\xb6\xf8\xb4\xcf\xb4\xd9~ (\xb0\xe6"
                           "\xb0\xed!) \xb4\xeb\xc3\xe6 \xc1\xf6\xb3\xaa\xc4\xa1\xb8\xe9 \xbe\xc8\xb5\xc7\xb4"
                           "\xc2 \xb9\xae\xc1\xa6\xc0\xd4\xb4\xcf\xb4\xd9! \xb2\xc0 \xc8\xae\xc0\xce\xb9\xd9\xb6"
                           "\xf8\xb4\xcf\xb4\xd9!"
                           );
        BSAssertFail();
    }
    if (!nID || !Link)
        BSAssertFail();
    CDBRecStream* pItemRow = static_cast<CRefInstanceGenerator*>(RefObj_GetData())->FindRowInTableByID(0xC, Link);
    if (!pItemRow)
    {
        LogPrintf(0x2000000, "Can't find associated item data [RefObjCommon ID: %d, RefItem ID: %d]",
                  nID, Link);
        BSAssertFail();
        return 0;
    }

    CRefRow item(pItemRow);
    int nItemID;
    item >> nItemID;
    if (nItemID != Link)
    {
        BSMessageBoxPrintf("ItemID don't differ with Link from RefObjItem");
        if (nItemID != Link && !BSAssertDialog(461, s_szReferenceDataFile, "dwItemID == m_dwLink"))
            DebugBreak();
    }
    item >> MaxStack >> ReqGender >> ReqStr >> ReqInt >> ItemClass >> SetID;
    if (!ItemClass)
    {
        BSMessageBoxPrintf("ItemClass must be not zero");
        if (!ItemClass && !BSAssertDialog(484, s_szReferenceDataFile, "m_btItemClass > 0"))
            DebugBreak();
    }
    item.ReadRange(Dur, FALSE, FALSE);
    item.ReadRange(PD, TRUE, FALSE);
    item.ReadRange(ER, TRUE, FALSE);
    item.ReadRange(PAR, TRUE, FALSE);
    item.ReadRange(BR, FALSE, FALSE);
    item.ReadRange(MD, TRUE, FALSE);
    item.ReadRange(MAR, TRUE, FALSE);
    item.ReadRange(PDStr, FALSE, TRUE);
    item.ReadRange(MDInt, FALSE, TRUE);
    item >> Quivered;
    for (int i = 0; i < 5; ++i)
        item >> Ammo_TID4[i];
    item >> SpeedClass >> TwoHanded >> Range;
    item.ReadRange(PAttackMin, FALSE, FALSE);
    item.ReadRange(PAttackMax, TRUE, FALSE);
    item.ReadRange(MAttackMin, FALSE, FALSE);
    item.ReadRange(MAttackMax, TRUE, FALSE);
    item.ReadRange(PAStrMin, FALSE, TRUE);
    item.ReadRange(PAStrMax, FALSE, TRUE);
    item.ReadRange(MAIntMin, FALSE, TRUE);
    item.ReadRange(MAIntMax, FALSE, TRUE);
    item.ReadRange(HR, TRUE, FALSE);
    item.ReadRange(CHR, FALSE, FALSE);

    CoolTimeID = 0;
    CoolTime = 0;
    for (int i = 0; i < PARAM_COUNT; ++i)
    {
        item >> Params[i].Param >> Params[i].Desc;
        std::string strDesc;
        String_ToLowerMbcs(Params[i].Desc.c_str(), &strDesc);
        if (!strcmp(strDesc.c_str(), "xxx"))
            continue;
        if (strDesc.find("cooltime") != std::string::npos)
        {
            if (!ReadCoolTime(strDesc, Params[i]))
                return 0;
            continue;
        }
        if (RefTypeID_Is(TypeID, 0, 3, 3, 3, 1) || RefTypeID_Is(TypeID, 0, 3, 3, 3, 3))
        {
            if (i == 0)
                Params[0].Param /= 1000;
        }
        else if (RefTypeID_Is(TypeID, 0, 3, 3, 13))
        {
            int nTID4 = TypeID >> 11;
            if (i == 0 && nTID4 >= 1 && nTID4 <= 3)
                BindSkill("Ooops! Item skill is not set..!! [%s]",
                                     "Ooops! Can't find Item bound skill [%s]");
        }
        else if (RefTypeID_Is(TypeID, 0, 3, 3, 1, 10) || RefTypeID_Is(TypeID, 0, 3, 3, 6, 2))
        {
            if (i == 0)
                BindSkill("Ooops! Fortress Item skill is not set..!! [%s]",
                                     "Ooops! Can't find Fortress Item bound skill [%s]");
        }
    }
    item >> MaxMagicOptCount;

    int nMaxMagicOpt = 9;
    if (RefTypeID_Is(TypeID, 0, 3, 1, 13, 1))
        nMaxMagicOpt = 2;
    else if (RefTypeID_Is(TypeID, 0, 3, 1, 13, 2))
        nMaxMagicOpt = 4;
    else if (RefTypeID_Is(TypeID, 0, 3, 1, 13, 3))
        nMaxMagicOpt = 1;
    else if (RefTypeID_Is(TypeID, 0, 3, 1, 13, 4))
        nMaxMagicOpt = 2;
    if (MaxMagicOptCount > nMaxMagicOpt)
    {
        BSMessageBoxPrintf(
                           "Attachable MagicOptCount has wrong value! (MagOptCount(%d) < 0 || MagOptCount(%d) > "
                           "%d)\t\t\t\t\t\t\t \xc0\xcc \xb8\xde\xbd\xc3\xc1\xf6 \xb9\xda\xbd\xba\xb0\xa1 \xc3"
                           "\xe2\xb7\xc2\xb5\xc7\xbe\xfa\xb4\xd9\xb4\xc2 \xb0\xcd\xc0\xba \xbe\xc6\xb9\xd9\xc5"
                           "\xb8 \xbd\xc3\xbd\xba\xc5\xdb define\xc0\xcc \xc0\xfb\xbf\xeb\xb5\xc7\xb8\xe9\xbc"
                           "\xad\t\t\t\t\t\t\t \xb8\xf0\xb5\xe7 \xbe\xc6\xc0\xcc\xc5\xdb\xbf\xa1 \xb8\xc5\xc1"
                           "\xf7\xbf\xc9\xbc\xc7 \xb0\xb9\xbc\xf6\xb8\xa6 \xc1\xa6\xc7\xd1\xc7\xcf\xb0\xd4 \xb5"
                           "\xc7\xbe\xfa\xb4\xd9. (UserMax = 9 : SystemMax = 12(3\xb0\xb3\xbf\xa9\xc0\xaf))\t\t"
                           "\t\t\t\t\t \xb6\xc7\xc7\xd1 \xb0\xa2\xb0\xa2\xc0\xc7 \xbe\xc6\xb9\xd9\xc5\xb8 \xbe"
                           "\xc6\xc0\xcc\xc5\xdb\xbf\xa1\xb5\xb5 \xb8\xc5\xc1\xf7\xbf\xc9\xbc\xc7 \xb0\xb9\xbc"
                           "\xf6\xb0\xa1 \xc1\xa6\xc7\xd1\xb5\xc7\xb4\xc2\xb5\xa5 GUST \xb5\xa5\xc0\xcc\xc5\xcd "
                           "\xbf\xc0\xb7\xf9\xb7\xce \xc0\xce\xc7\xcf\xbf\xa9\t\t\t\t\t\t\t \xb8\xc5\xc1\xf7\xbf"
                           "\xc9\xbc\xc7 \xb0\xb9\xbc\xf6\xb0\xa1 \xb4\xd9\xb8\xa6 \xb0\xe6\xbf\xec\xbf\xa1 \xb9"
                           "\xdf\xbb\xfd\xc7\xd1\xb4\xd9. \xb9\xae\xc0\xc7\xbb\xe7\xc7\xd7\xc0\xba \xb0\xb3\xb9"
                           "\xdf" "1\xbd\xc7 \xc7\xe3\xbd\xc2\xbf\xed\xbf\xa1\xb0\xd4~~"
                           , MaxMagicOptCount, MaxMagicOptCount,
                           nMaxMagicOpt);
        BSAssertFail();
        return 0;
    }
    item >> ChildItemCount;
    if (RefTypeID_Is(TypeID, 0, 3, 1, 13) && ChildItemCount > 1)
    {
        BSMessageBoxPrintf(
                           "Attachable AvatarItem Count has wrong value! (ItemCount(%d) < 0 || ItemCount(%d) > %"
                           "d)\t\t\t\t\t\t\t\t \xc0\xcc \xb8\xde\xbd\xc3\xc1\xf6 \xb9\xda\xbd\xba\xb0\xa1 \xc3"
                           "\xe2\xb7\xc2\xb5\xc7\xbe\xfa\xb4\xd9\xb4\xc2 \xb0\xcd\xc0\xba \xbe\xc6\xb9\xd9\xc5"
                           "\xb8 \xbd\xc3\xbd\xba\xc5\xdb define\xc0\xcc \xc0\xfb\xbf\xeb\xb5\xc7\xb8\xe9\xbc"
                           "\xad\t\t\t\t\t\t\t\t \xbe\xc6\xb9\xd9\xc5\xb8 \xbe\xc6\xc0\xcc\xc5\xdb\xbf\xa1 Add-o"
                           "n \xbe\xc6\xc0\xcc\xc5\xdb\xc0\xcc \xba\xce\xc2\xf8 \xb0\xa1\xb4\xc9\xc7\xd1\xc1\xf6"
                           " \xbf\xa9\xba\xce\xb8\xa6 \xc3\xbc\xc5\xa9\xc7\xcf\xb4\xc2 \xc4\xc3\xb7\xb3\xc0\xbb "
                           "\xc3\xdf\xb0\xa1\xc7\xcf\xbf\xb4\xb4\xd9.\t\t\t\t\t\t\t\t Gust \xb5\xa5\xc0\xcc\xc5"
                           "\xcd \xc0\xd4\xb7\xc2 \xbd\xc7\xbc\xf6\xb7\xce \xbe\xc6\xb9\xd9\xc5\xb8 \xbe\xc6\xc0"
                           "\xcc\xc5\xdb \xba\xce\xc2\xf8 \xb0\xb9\xbc\xf6 \xb9\xfc\xc0\xa7\xb8\xa6 \xb9\xfe\xbe"
                           "\xee\xb3\xaa\xb4\xc2 \xb0\xaa\xc0\xbb \xc0\xd4\xb7\xc2\xc7\xcf\xbf\xb4\xb4\xd9.\t\t"
                           "\t\t\t\t\t\t \xb9\xae\xc0\xc7\xbb\xe7\xc7\xd7\xc0\xba \xb0\xb3\xb9\xdf" "1\xbd\xc7 "
                           "\xc7\xe3\xbd\xc2\xbf\xed\xbf\xa1\xb0\xd4~~"
                           , ChildItemCount, ChildItemCount, 1);
        BSAssertFail();
        return 0;
    }
    item >> m_dw528;

    // The data stream parameters: Params[1..4] of 3/3/13/14, Params[1..2] of 3/3/13/15, those
    // whose Param is 1.
    BOOL bLimitItem = RefTypeID_Is(TypeID, 0, 3, 3, 13, 15);
    if (RefTypeID_Is(TypeID, 0, 3, 3, 13, 14) || bLimitItem)
    {
        pLinkTables = new RefObjItemLinkTables;
        int nCount = bLimitItem ? 3 : 5;
        for (int i = 1; i < nCount; ++i)
        {
            if (Params[i].Param == 1)
                pLinkTables->ParseDataStreams(Params[i].Desc);
        }
    }

    RegisterSpecialItem(TypeID, RefObjItem_GetSpecialItemIDSet(), nID, CodeName128);
    CSpecialCodeList* pList = CSpecialCodeList::GetItemList();
    if (!pList)
        BSAssertFail();
    pList->ApplyToItem(this);

    // FixedTermCosItem (3/3/3/2): the slot values of Params[1].Desc into m_setSlot.
    if (RefTypeID_Is(TypeID, 0, 3, 3, 3, 2) && Params[1].Desc != "xxx")
        ReadFixedTermSlots();

    if (RefTypeID_Is(TypeID, 0, 3, 1, 7, 4))
    {
        BSMessageBoxPrintf("Ooops! Check TypeID! Applyed Avatar Item system. Why exist this event "
                           "item! [%s]", CodeName128.c_str());
        BSAssertFail();
        return 0;
    }
    return nID;
}

// The data stream objects of the tags (classes of RefDataMisc.h), NULL for an unknown tag.
static sDataStream* RefObjItem_CreateDataStream(DWORD dwTag)
{
    switch (dwTag)
    {
    case 'UIU1': return new UIU;
    case 'USU1': return new USU;
    case 'PSU1': return new PSU;
    case 'UIL1': return new UIL;
    case 'USL1': return new USL;
    case 'UQL1': return new UQL;
    case 'BFI1': return new BUFF_ITEM;
    case 'BCS1': return new BUF_CHARACTER_STATUS;
    }
    return NULL;
}

// The insert of the three maps: a name that is already there asserts (and keeps the first).
static void RefObjItem_InsertDataStream(RefObjItemLinkTables::DataStreamMap& map,
                                        sDataStream* pStream)
{
    if (map.find(pStream->m_strName) != map.end())
        BSAssertFail();
    map.insert(std::make_pair(pStream->m_strName, pStream));
}

void RefObjItemLinkTables::ParseDataStreams(const std::string& strDesc)
{
    if (strDesc.size() > 0x80)
        BSAssertFail();
    std::string strTag;
    int nPos = sDataStream_ExtractToken(strDesc, 0, NULL, "[", strTag);
    for (;;)
    {
        nPos = sDataStream_ExtractToken(strDesc, nPos, NULL, ":", strTag);
        sDataStream* pStream = RefObjItem_CreateDataStream(Util_PackFourCC(strTag));
        if (!pStream)
        {
            // An unknown tag ends the list (the original calls Parse through NULL).
            BSAssertFail();
            BSAssertFail();
            return;
        }
        if (!pStream->Parse(strDesc, &nPos))
        {
            BSAssertFail();
            delete pStream;
            return;
        }
        RefObjItem_InsertDataStream(this->mapAll, pStream);
        if (pStream->m_nTarget == sDataStream::TARGET_A)
            RefObjItem_InsertDataStream(this->mapA, pStream);
        else if (pStream->m_nTarget == sDataStream::TARGET_P)
            RefObjItem_InsertDataStream(this->mapP, pStream);
        else
            BSAssertFail();
        nPos = sDataStream_ExtractToken(strDesc, nPos, ",", "[", strTag);
        if (nPos == -1)
            return;
    }
}

BOOL RefObjItem::IsWithinMaxStack(WORD wCount) const
{
    if (!this)
        BSAssertFail();
    return (int)wCount <= this->MaxStack;
}

BOOL RefObj_IsEquipItem(const RefObjCommon* pObj)
{
    if (!pObj)
    {
        BSAssertFail();
        return FALSE;
    }
    return RefTypeID_Is(pObj->TypeID, 0, 3, 1);
}

BOOL RefObj_IsEquipOfCountry(const RefObjCommon* pObj, BYTE btRarity)
{
    return RefTypeID_Is(pObj->TypeID, 0, 3, 1) && btRarity == pObj->Rarity;
}

BOOL RefObj_IsValidSlotForItem(const RefObjCommon* pObj, BYTE btSlot)
{
    if (RefObj_IsEquipItem(pObj))
        return btSlot < 12;
    return btSlot == 0;
}

void RefObjItem::GetDurabilityRange(int& nMin, int& nMax) const
{
    if (!RefObj_IsEquipItem(this))
        return;
    if (RefObj_IsAccessoryType(this->TypeID))
    {
        nMin = 1;
        nMax = 1;
    }
    else if (RefTypeID_Is_3_1_13_4(this->TypeID))
    {
        nMin = 0;
        nMax = 0;
    }
    else
    {
        nMin = (int)(__int64)this->Dur.L;
        nMax = (int)(__int64)this->Dur.U;
    }
}

BOOL RefObjItem::IsValidDurability(DWORD dwValue) const
{
    if (!this)
        BSAssertFail();
    if (!RefTypeID_Is(this->TypeID, 0, 3, 1))
        return FALSE;
    BOOL bEquip = RefObj_IsEquipItem(this);
    int nMin = 0;
    int nMax = 0;
    GetDurabilityRange(nMin, nMax);
    if (!bEquip)
        return dwValue == (DWORD)nMin;
    if (RefObj_IsAccessoryType(this->TypeID) || RefTypeID_Is_3_1_13_4(this->TypeID))
        return dwValue == (DWORD)nMin;
    return (DWORD)nMin <= dwValue && (DWORD)nMax >= dwValue;
}

BOOL RefObjItem::IsValidDurabilityOrStack(DWORD dwValue) const
{
    WORD w = this->TypeID;
    if (w & 2)
        return dwValue == 0;
    if (RefTypeID_Is(w, 0, 3, 3))
        return IsWithinMaxStack((WORD)dwValue);
    if (!RefTypeID_Is(w, 0, 3, 1))
        return dwValue == 0;
    return IsValidDurability(dwValue);
}

// CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE | NORM_IGNOREKANATYPE) of the first cch
// characters.
static BOOL RefObj_CodeNameStartsWith(const std::string& strCodeName, const char* psz, int cch)
{
    return CompareStringA(0x400, 0x10001, strCodeName.c_str(), cch, psz, cch) == CSTR_EQUAL;
}

void RefObjItem::RegisterSpecialItem(const WORD& wTypeID, stdext::hash_set<int>& setID, int nID,
                                     const std::string& strCodeName)
{
    WORD w = wTypeID;
    if (RefTypeID_Is(w, 0, 3, 3, 8) || RefTypeID_Is(w, 0, 3, 2)
        || RefObjTID_IsItemEtcType13(wTypeID)
        || RefObj_CodeNameStartsWith(strCodeName, "ITEM_QNO", 8)
        || RefObj_CodeNameStartsWith(strCodeName, "ITEM_QTUTORIAL", 14)
        || RefObj_CodeNameStartsWith(strCodeName, "ITEM_QSP", 8)
        || RefObj_CodeNameStartsWith(strCodeName, "ITEM_QCX", 8)
        || RefObj_CodeNameStartsWith(strCodeName, "ITEM_ETC_E", 10)
        || RefObj_CodeNameStartsWith(strCodeName, "SN_ITEM_EVENT", 13)
        || RefObj_CodeNameStartsWith(strCodeName, "SN_ITEM_ETC_TAIWAN_50000_GOLD", 29))
    {
        setID.insert(nID);
    }
}

// ---------------------------------------------------------------------------------------------
// RefObjChar

RefObjChar::RefObjChar()
    : InventorySize(0), CanStore(0)
{
}

RefObjChar::~RefObjChar()
{
}

static BOOL RefObjChar_IsCos(WORD w, int nTID4)
{
    return RefTypeID_Is(w, 1, 1, 2, 3, nTID4);
}

int RefObjChar::Read(CRefRow& row, int nReserved)
{
    int nID = RefObjCommon::Read(row, nReserved);
    if (!nID || !Link)
    {
        BSMessageBoxPrintf("ObjCommon ID can't be found within RefObjChar");
        if ((!nID || !Link) && !BSAssertDialog(1147, s_szReferenceDataFile,
                                               "dwObjCommon != NULL && m_dwLink != NULL"))
            DebugBreak();
    }
    CDBRecStream* pCharRow = static_cast<CRefInstanceGenerator*>(RefObj_GetData())->FindRowInTableByID(0xD, Link);
    if (!pCharRow)
    {
        LogPrintf(0x2000000,
                  "Can't find associated character data [RefObjCommon ID: %d, RefChar ID: %d]",
                  nID, Link);
        BSAssertFail();
#ifdef SR_GAMESERVER
        // The game server's copy (RefObjChar::vf01 0x6A58F0) returns 0 here (xor eax, eax).
        return 0;
#else
        return nID;
#endif
    }

    CRefRow ch(pCharRow);
    int nCharID;
    ch >> nCharID;
    if (nCharID != Link)
    {
        BSMessageBoxPrintf("CharID don't differ with Link from RefObjChar");
        if (nCharID != Link && !BSAssertDialog(1190, s_szReferenceDataFile, "dwCharID == m_dwLink"))
            DebugBreak();
    }
    ch >> Lvl >> CharGender >> MaxHP >> MaxMP;
    if (RefTypeID_Is(TypeID, 1, 1, 2, 1) && !MaxHP
        && !BSAssertDialog(1201, s_szReferenceDataFile, "m_dwMaxHP > 0"))
        DebugBreak();
    for (int i = 0; i < 32; ++i)
        ch >> Resist[i];
    ch >> InventorySize;
    BYTE btStore1, btStore2, btStore3, btStore4;
    ch >> btStore1 >> btStore2 >> btStore3 >> btStore4;
    CanStore = (WORD)((4 * (btStore1 & 7 | (btStore4 << 9))) | (CanStore & 3)
        | (32 * (btStore2 & 3 | (4 * (btStore3 & 0xF)))) & 0x7FF);
    BYTE btCanBeVehicle, btCanControl;
    ch >> btCanBeVehicle >> btCanControl;
    Flags |= (btCanBeVehicle != 0 ? REFOBJ_CAN_BE_VEHICLE : 0)
        | (btCanControl != 0 ? REFOBJ_CAN_CONTROL : 0);
    ch >> DamagePortion >> MaxPassenger >> AssocTactics >> PD >> MD >> PAR >> MAR >> ER >> BR
       >> HR >> CHR >> ExpToGive >> CreepType >> Knockdown >> KO_RecoverTime;
    if (Knockdown && !KO_RecoverTime)
        KO_RecoverTime = 3000;
    HasDefaultSkill = FALSE;
    for (int i = 0; i < 10; ++i)
    {
        ch >> DefaultSkill[i];
        if (DefaultSkill[i])
            HasDefaultSkill = TRUE;
    }
    ch.Skip();                                  // TextureType
    for (int i = 0; i < 10; ++i)
        ch >> Except[i].Value;
    ch >> m_n3FC;

    DecreaseHGPPerSec = 0.0f;
    if (RefObjChar_IsCos(TypeID, 3))
    {
        float f = (float)(100.0 / (double)(unsigned int)(60 * Except[3].Value));
        DecreaseHGPPerSec = f;
        if (f <= 0.000001)
        {
            LogPrintf(0x2000001,
                      "RefObjChar::ExtractData!!!! m_fDecreaseHGPPerSec <= _EPSILON. "
                      "CosCodeName[%s], DecreaseHGPPerSec[%f]", CodeName128.c_str(), (double)f);
        }
    }
    // The special monster code list (SM dword_8a8940 / GS dword_D6AA10, created by a dynamic
    // initializer): asserted, then used even when it does not exist.
    CSpecialCodeList* pMonsterList = CSpecialCodeList::GetMonsterList();
    if (!pMonsterList)
        BSAssertFail();
    pMonsterList->ApplyToChar(this);

    if (RefObjChar_IsCos(TypeID, 3))
    {
        if (InventorySize)
        {
            if (!BSAssertDialog(1315, s_szReferenceDataFile,
                                "!\"Goldpet'InventorySize isn't 0\""))
                DebugBreak();
            exit(1);
        }
    }
    else if (RefObjChar_IsCos(TypeID, 4) && InventorySize != 140)
    {
        if (!BSAssertDialog(1333, s_szReferenceDataFile, "!\"Silkpet'InventorySize isn't max(140)\""))
            DebugBreak();
        exit(1);
    }
    return nID;
}

// ---------------------------------------------------------------------------------------------
// RefObjStruct

void RefObj_AddUniqueLinkedID(RefRegionRow* pRegion, RefObjCommon* pObj)
{
    std::vector<RefObjCommon*>& vec = pRegion->vecStruct;
    // A duplicate is not added again (the original asserts and adds it).
    if (std::find(vec.begin(), vec.end(), pObj) != vec.end())
    {
        BSAssertFail();
        return;
    }
    vec.push_back(pObj);
}

int RefObjStruct::Read(CRefRow& row, int nReserved)
{
    int nID = RefObjCommon::Read(row, nReserved);
    if (!nID || !Link)
        BSAssertFail();
    CDBRecStream* pStructRow = static_cast<CRefInstanceGenerator*>(RefObj_GetData())->FindRowInTableByID(0xE, Link);
    if (!pStructRow)
    {
        BSAssertFail();
        return nID;
    }
    CRefRow st(pStructRow);
    int nStructID;
    DWORD dwUnused;
    st >> nStructID;
    if (nStructID != Link)
        BSAssertFail();
    st >> dwUnused;
    if (pRegion)
        RefObj_AddUniqueLinkedID(pRegion, this);
    return nID;
}

// ---------------------------------------------------------------------------------------------
// Slot 0xB

CDBRecStream* CRefInstanceGenerator::FindRowInTableByID(unsigned int nSlot, int nID)
{
    CReferenceData* pData = this;
    RefTableEntry* pTable = pData->m_pTables->at(nSlot);
    if (!pTable)
        BSAssertFail();
    for (CDBRecordList::iterator it = pTable->m_listRows.begin(); it != pTable->m_listRows.end();
         ++it)
    {
        CDBRecStream* pRow = static_cast<CDBRecStream*>(*it);
        switch (nSlot)
        {
        case 3:
        case 0x11:
            if (*(const int*)(pRow + 1) == nID)
                return pRow;
            break;
        case 0xC:
        case 0xD:
        case 0xE:
        {
            // The first column, read without moving the row's position.
            int nReadPos = pRow->m_nReadPos;
            int nFieldCount = pRow->m_nFieldCount;
            pRow->m_nFieldCount = 0;
            pRow->m_nReadPos = 0;
            if (pRow->m_nWritePos < 4)
                BSAssertFail();
            int nKey = *(const int*)(pRow->m_pBuffer + pRow->m_nReadPos);
            pRow->m_nReadPos = nReadPos;
            pRow->m_nFieldCount = nFieldCount;
            if (nKey == nID)
                return pRow;
            break;
        }
        default:
            BSAssertFail();
            break;
        }
    }
    return NULL;
}

int CRefInstanceGenerator::BuildRefObjCommon(RefTableEntry* pTable, unsigned int)
{
    CReferenceData* pData = this;
    if (pTable->m_listRows.size() == 0)
        return 0;
    for (CDBRecordList::iterator it = pTable->m_listRows.begin(); it != pTable->m_listRows.end();
         ++it)
    {
        if (!RefObjCommon::ReadAndCreate(pData, *it))
        {
            BSAssertFail();
            return 0;
        }
    }
    PostProcessObjCommon();
    return 1;
}

static void RefData_FillTemplateObj(const RefObjCommon* pTemplate, RefObjCommon* pObj, int nID,
                                    const char* pszCodeName, WORD wTypeID)
{
    pObj->CopyFrom(*pTemplate);
    pObj->ID = nID;
    pObj->OrgObjID = 0;
    pObj->CodeName128.assign(pszCodeName, strlen(pszCodeName));
    pObj->ObjName128.clear();
    pObj->OrgObjCodeName128.clear();
    pObj->Flags = 0;
    pObj->MaxContain = 0;
    pObj->Link = 0;
    pObj->TypeID = wTypeID;
    pObj->Country = 3;
}

void RefData_CreateDummyObj(const RefObjCommon* pTemplate, RefObjCommon* pObj)
{
    RefData_FillTemplateObj(pTemplate, pObj, -1, "DUMMY_OBJECT", 84);
}

void RefData_CreateEventDaemonObj(const RefObjCommon* pTemplate, RefObjCommon* pObj)
{
    RefData_FillTemplateObj(pTemplate, pObj, -2, "EVENT_DAEMON", 116);
}

BOOL RefData_RegisterByLevel(CReferenceData::RefObjByLevelHashMap& hash,
                             const std::string& strCodeName, RefObjCommon* pObj)
{
    CReferenceData::RefObjVector* pVec;
    CReferenceData::RefObjByLevelHashMap::iterator it = hash.find(strCodeName);
    if (it == hash.end())
    {
        pVec = new CReferenceData::RefObjVector;
        pVec->resize(140, NULL);
        hash.insert(std::make_pair(strCodeName, pVec));
    }
    else
    {
        pVec = it->second;
    }
    unsigned int nSlot = (unsigned int)(static_cast<RefObjChar*>(pObj)->Lvl - 1);
    if (pVec->at(nSlot))
    {
        BSAssertFail();
        return FALSE;
    }
    pVec->at(nSlot) = pObj;
    return TRUE;
}

BOOL RefData_RegisterSiegeGuarderRef(CReferenceData::RefObjByLevelHashMap& hash,
                                     const std::string& strCodeName, RefObjCommon* pObj)
{
    WORD w = pObj->TypeID;
    if (!(w & 2) || (w & 0x1C) != 4
        || (!RefObj_IsSiegeGuard_TID4_1(w) && !RefObj_IsSiegeGuard_TID4_4(w)
            && !RefObj_IsSiegeGuard_TID4_3(w)))
        BSAssertFail();
    return RefData_RegisterByLevel(hash, strCodeName, pObj);
}

BOOL RefData_RegisterMercenaryRef(const std::string& strCodeName,
                                  CReferenceData::RefObjByLevelHashMap& hash, RefObjCommon* pObj)
{
    WORD w = pObj->TypeID;
    if (!(w & 2) || (w & 0x1C) != 4 || !RefObj_IsGuildMercenary(w))
        BSAssertFail();
    return RefData_RegisterByLevel(hash, strCodeName, pObj);
}

void CRefInstanceGenerator::PostProcessObjCommon()
{
    CReferenceData* pData = this;
    CReferenceData::RefObjHashMap& hashObj = pData->m_hashRefObj;
    CReferenceData::RefObjHashMap::iterator it;

    // IndexObjByCodeName (0x4aa640).
    for (it = hashObj.begin(); it != hashObj.end(); ++it)
    {
        if (pData->m_hashRefObjByCodeName.find(it->second->CodeName128)
            != pData->m_hashRefObjByCodeName.end())
            BSAssertFail();
        pData->m_hashRefObjByCodeName.insert(std::make_pair(it->second->CodeName128, it->second));
    }
    // IndexObjByLinkName (0x4aa780): the ID of the original object of the same TID1 / TID2.
    for (it = hashObj.begin(); it != hashObj.end(); ++it)
    {
        RefObjCommon* pObj = it->second;
        if (pObj->OrgObjCodeName128.empty())
            continue;
        CReferenceData::RefObjByCodeNameHashMap::iterator itOrg =
            pData->m_hashRefObjByCodeName.find(pObj->OrgObjCodeName128);
        RefObjCommon* pOrg = itOrg == pData->m_hashRefObjByCodeName.end() ? NULL : itOrg->second;
        WORD w = pObj->TypeID;
        if (((w & 0x1C) == 4 && (w & 0x60) == 0x40 && (w & 0x780) == 0x280)
            || ((w & 0x1C) == 4 && (w & 0x60) == 0x40 && (w & 0x780) == 0x100
                && (w & 0xF800) == 0x800))
            continue;
        if (!pOrg || ((BYTE)w ^ (BYTE)pOrg->TypeID) & 0x1C || ((BYTE)w ^ (BYTE)pOrg->TypeID) & 0x60)
            pObj->OrgObjID = 0;
        else
            pObj->OrgObjID = pOrg->ID;
    }
    // BuildHunterMonsterList / BuildThiefMonsterList (RefDataMisc.cpp).
    BuildHunterMonsterList();
    BuildThiefMonsterList();
    // BuildMercenaryList (0x4aaaa0; the game server's copy 0x6BBA60): the first failure stops
    // the list (both binaries return after the log line).
    for (it = hashObj.begin(); it != hashObj.end(); ++it)
    {
        RefObjCommon* pObj = it->second;
        if (RefTypeID_Is(pObj->TypeID, 1, 1, 2, 3, 5)
            && !RefData_RegisterMercenaryRef(pObj->OrgObjCodeName128, pData->m_hashMercenary,
                                             pObj))
        {
            LogPrintf(0x2000000, "Initialize Build Mercenary Failed!! RefObjCodeName[%s]",
                      pObj->CodeName128.c_str());
            break;
        }
    }
    // BuildMonsterTypeTable (0x4aacb0): the monsters except hunters and thieves, by level.
    pData->m_vecMonsterByLevel.resize(140);
    for (it = hashObj.begin(); it != hashObj.end(); ++it)
    {
        RefObjCommon* pObj = it->second;
        WORD w = pObj->TypeID;
        if (!RefTypeID_Is(w, 1, 1, 2, 1) || RefTypeID_Is(w, 1, 1, 2, 1, 2)
            || RefTypeID_Is(w, 1, 1, 2, 1, 3))
            continue;
        unsigned int nLevel = (unsigned int)(static_cast<RefObjChar*>(pObj)->Lvl - 1);
        if (nLevel >= 0x8C)
            BSAssertFail();
        pData->m_vecMonsterByLevel.at(nLevel).push_back(pObj);
    }
    // BuildTrapMonsterList (RefDataMisc.cpp) and BuildEventItemList (0x4ab0a0, RefDataQuest.cpp).
    BuildTrapMonsterList(std::string("TQ"));
    BuildEventItemList();
    // BuildSiegeGuarderList (0x4aab70): the first failure stops the list.
    for (it = hashObj.begin(); it != hashObj.end(); ++it)
    {
        RefObjCommon* pObj = it->second;
        WORD w = pObj->TypeID;
        if (RefObj_IsSiegeGuard_TID4_1(w) || RefObj_IsSiegeGuard_TID4_4(w)
            || RefObj_IsSiegeGuard_TID4_3(w))
        {
            if (!RefData_RegisterSiegeGuarderRef(pData->m_hashSiegeGuarder,
                                                 pObj->OrgObjCodeName128, pObj))
            {
                LogPrintf(0x2000000, "Initialize Build SiegeGuarder Failed!! RefObjCodeName[%s]",
                          pObj->CodeName128.c_str());
                break;
            }
        }
    }
    // CountSpecialItems (0x4adce0).
    for (it = hashObj.begin(); it != hashObj.end(); ++it)
    {
        if (RefTypeID_Is(it->second->TypeID, 0, 3, 3, 10, 4))
            pData->m_vecSpecialItem.push_back(it->second);
    }

    RefObjCommon* pTemplate = pData->FindRefObjByCodeName("STORE_CH_GATE");
    if (!pTemplate)
        BSAssertFail();
    RefObjCommon* pDummy = new RefObjDummy;
    RefData_CreateDummyObj(pTemplate, pDummy);
    if (pData->FindRefObj(-1))
        BSAssertFail();
    if (pData->m_hashRefObjByCodeName.find(pDummy->CodeName128)
        != pData->m_hashRefObjByCodeName.end())
        BSAssertFail();
    hashObj.insert(std::make_pair(-1, pDummy));
    pData->m_hashRefObjByCodeName.insert(std::make_pair(pDummy->CodeName128, pDummy));

    RefObjCommon* pDaemon = new RefObjEventDaemon;
    RefData_CreateEventDaemonObj(pTemplate, pDaemon);
    if (pData->FindRefObj(-2))
        BSAssertFail();
    if (pData->m_hashRefObjByCodeName.find(pDaemon->CodeName128)
        != pData->m_hashRefObjByCodeName.end())
        BSAssertFail();
    hashObj.insert(std::make_pair(-2, pDaemon));
    pData->m_hashRefObjByCodeName.insert(std::make_pair(pDaemon->CodeName128, pDaemon));
}

// ---------------------------------------------------------------------------------------------
// CRefCharGen

void CRefCharGen_AddItemToRaceList(CRefCharGenGender& gender, int nRefObjID)
{
    RefObjCommon* pObj = RefObj_GetData()->FindRefObj(nRefObjID);
    if (!pObj)
        BSAssertFail();
    WORD w = pObj->TypeID;
    std::vector<DWORD>* pVec = NULL;
    if (w & 2)
    {
        if ((w & 0x1C) == 4)
            pVec = &gender.vecCharObjID;
    }
    else if ((w & 0x1C) == 0xC && (w & 0x60) == 0x20)
    {
        pVec = &gender.vecItemObjID;
    }
    if (!pVec || std::find(pVec->begin(), pVec->end(), (DWORD)nRefObjID) != pVec->end())
    {
        BSAssertFail();
        return;
    }
    pVec->push_back(nRefObjID);
}

void CRefCharGen_AddItemByRace(BYTE btGender, CRefCharGenRace& race, int nRefObjID)
{
    if (btGender < 2)
    {
        CRefCharGen_AddItemToRaceList(race.vecGender.at(btGender), nRefObjID);
    }
    else if (btGender == 2)
    {
        for (unsigned int i = 0; i < race.vecGender.size(); ++i)
            CRefCharGen_AddItemToRaceList(race.vecGender.at(i), nRefObjID);
    }
    else
    {
        BSAssertFail();
    }
}

void CRefCharGen::AddEntry(int nRefObjID)
{
    RefObjCommon* pObj = RefObj_GetData()->FindRefObj(nRefObjID);
    if (!pObj)
    {
        LogPrintf(0x2000001,
                  "[CRefCharGen::AddEntry] There is no Refobj like this or Service is 0 (ObjID : %d)",
                  nRefObjID);
        return;
    }
    WORD w = pObj->TypeID;
    BYTE btCountry = pObj->Country;
    BYTE btGender = 0xFF;
    // GS 0x6A29A0 / SM 0x48d790: an object that is neither a player character nor a gendered
    // item asserts twice; a gender of 0xFF once.
    bool bKnown = false;
    if (w & 2)
    {
        if ((w & 0x1C) == 4)
        {
            btGender = static_cast<RefObjChar*>(pObj)->CharGender;
            bKnown = true;
        }
    }
    else if ((w & 0x1C) == 0xC && (w & 0x60) == 0x20)
    {
        btGender = static_cast<RefObjItem*>(pObj)->ReqGender;
        bKnown = true;
    }
    if (!bKnown)
        BSAssertFail();
    if (!bKnown || btGender == 0xFF)
        BSAssertFail();
    if (btCountry < 3)
    {
        CRefCharGen_AddItemByRace(btGender, m_vecRace.at(btCountry), nRefObjID);
    }
    else if (btCountry == 3)
    {
        for (unsigned int i = 0; i < 3; ++i)
            CRefCharGen_AddItemByRace(btGender, m_vecRace.at(i), nRefObjID);
    }
    m_setObjID.insert(nRefObjID);
}

int CRefCharGen::ReadRow(CRefRow& row)
{
    DWORD dwService;
    int nRefObjID;
    row >> dwService >> nRefObjID;
    if (dwService)
        AddEntry(nRefObjID);
    return 1;
}

BOOL CRefCharGen::IsAllowedItem(int nItemID, BYTE btRace, BYTE btGender)
{
    if (m_setObjID.find(nItemID) == m_setObjID.end())
        return FALSE;
    RefObjCommon* pObj = RefObj_GetData()->FindRefObj(nItemID);
    if (!pObj || !RefTypeID_Is(pObj->TypeID, 0, 3, 1))
    {
        BSAssertFail();
        return FALSE;
    }
    if (pObj->Country != btRace && pObj->Country != 3)
        return FALSE;
    BYTE btReqGender = static_cast<RefObjItem*>(pObj)->ReqGender;
    return btReqGender == btGender || btReqGender == 2;
}

BOOL CRefCharGen::ValidateNewCharacter(int nRefObjID, const int* anItemID)
{
    CRefCharGen& gen = *this;
    if (!nRefObjID)
        return FALSE;
    RefObjCommon* pObj = RefObj_GetData()->FindRefObj(nRefObjID);
    if (!pObj || !RefTypeID_Is(pObj->TypeID, 1, 1, 1))
        return FALSE;
    BYTE btRace = pObj->Country;
    BYTE btGender = static_cast<RefObjChar*>(pObj)->CharGender;
    for (int i = 0; i < 4; ++i)
    {
        if (anItemID[i] && gen.IsAllowedItem(anItemID[i], btRace, btGender) != 1)
            return FALSE;
    }
    return TRUE;
}

int CRefInstanceGenerator::BuildRefCharGenData(RefTableEntry* pTable, unsigned int)
{
    CReferenceData* pData = this;
    if (pTable->m_listRows.size() == 0)
        return 0;
    for (CDBRecordList::iterator it = pTable->m_listRows.begin(); it != pTable->m_listRows.end();
         ++it)
    {
        CRefRow row(static_cast<CDBRecStream*>(*it));
        if (!pData->m_RefCharGen.ReadRow(row))
        {
            BSAssertFail();
            return 0;
        }
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Skill tables

int RefRec_Read(const CRefSkillMastery& rec, RefSkillMasteryData& r)
{
    r = rec.Columns();
    return r.ID;
}

int RefRec_Read(const CRefSkill& rec, RefSkill& r)
{
    if (!rec.m_Data.Service)
        return 0;
    static_cast<RefSkillRow&>(r) = rec.m_Data;              // the row part only (560 bytes)
    return r.ID;
}

template <class TRec, class T, class TMap, TMap CReferenceData::*pMap>
int CRefInstanceGenerator::BuildUnique(RefTableEntry* pTable)
{
    CReferenceData* pData = this;
    if (pTable->m_listRows.size() == 0)
        return 0;
    for (CDBRecordList::iterator it = pTable->m_listRows.begin(); it != pTable->m_listRows.end();
         ++it)
    {
        T* pRow = new T;
        int nKey = RefRec_Read(*static_cast<TRec*>(*it), *pRow);
        if (!nKey)
        {
            delete pRow;
            continue;
        }
        typename TMap::iterator itFound = (pData->*pMap).find(nKey);
        if (itFound != (pData->*pMap).end() && itFound->second)
        {
            delete pRow;
            BSAssertFail();
            BSAssertFail();
            return 0;
        }
        (pData->*pMap).insert(typename TMap::value_type(nKey, pRow));
    }
    return 1;
}

int CRefInstanceGenerator::BuildRefSkillMastery(RefTableEntry* pTable, unsigned int)
{
    return BuildUnique<CRefSkillMastery, RefSkillMasteryData,
        CReferenceData::RefSkillMasteryMap, &CReferenceData::m_mapSkillMastery>(pTable);
}

int CRefInstanceGenerator::BuildRefSkill(RefTableEntry* pTable, unsigned int)
{
    BuildUnique<CRefSkill, RefSkill, CReferenceData::RefSkillMap,
        &CReferenceData::m_mapSkill>(pTable);
    BuildRefSkillByCodename();
    return 1;
}

void CRefInstanceGenerator::BuildRefSkillByCodename()
{
    CReferenceData* pData = this;
    for (CReferenceData::RefSkillMap::iterator it = pData->m_mapSkill.begin();
         it != pData->m_mapSkill.end(); ++it)
    {
        RefSkill* pSkill = it->second;
        std::string strCode(pSkill->Basic_Code.c_str());
        BOOL bExists = pData->m_mapSkillByCodeName.find(strCode)
            != pData->m_mapSkillByCodeName.end();
        if (bExists
            && !BSAssertDialog(2383,
                   // The header's path as each project saw it (GS 0x6F6A36).
#ifdef SR_GAMESERVER
                   "d:\\work2005\\source\\silkroadonline\\server\\sr_gameserver\\../"
#else
                   "d:\\work2005\\source\\silkroadonline\\server\\sr_shardmanager\\../"
#endif
                   "ServerCommon/RefInstanceGenerator.h",
                   "m_RefSkillByCodename.end() == "
                   "m_RefSkillByCodename.find(pRefSkill->m_Basic_Code.c_str())"))
            DebugBreak();
        pData->m_mapSkillByCodeName.insert(std::make_pair(pSkill->Basic_Code, pSkill));
    }
}
