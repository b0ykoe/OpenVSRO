#pragma once

#include <string>
#include <vector>
#include "BSLib/StdextHash.h"

#include "ServerCommon/ReferenceData.h"

// The reference tables and helpers of SR_ShardManager that belong to no larger family: set item
// groups, HWAN levels, events, default quests, the collection book, the monster lists by kind,
// the special item / monster code lists, the sDataStream item parameters and a few TypeID tests.

// ---------------------------------------------------------------------------------------------
// Row readers (each returns the row's key, 0 for a row that is dropped)

// RefData_ReadIdBytePairs5 (0x497620): Service (BYTE, not looked at), then five (ID, BYTE)
// pairs; the pairs with an ID are appended.
void RefData_ReadIdBytePairs5(CRefRow& row, RefIdBytePairs& r);

// ---------------------------------------------------------------------------------------------
// Table loaders and builders (slots of CRefInstanceGenerator::BuildFromTable)

// ---------------------------------------------------------------------------------------------
// Gacha item sets (slot 0x47)
struct RefObjItem;

// One "<T:...>" part of a "[BIIV]" free parameter (16 bytes, not initialised by the original).
struct CGachaFreeParamEntry
{
    enum
    {
        TYPE_DURABILITY = 'D',                   // D:value
        TYPE_MAGIC_OPTION = 'M',                 // M:code,level,value
        TYPE_OPT_LEVEL = 'O',                    // O:value
        TYPE_VALUE = 'V',                        // V:value
    };

    BYTE             bValid;                     // +0   1
    BYTE             btType;                     // +1   TYPE_*
    BYTE             btLevel;                    // +2   M: the MLevel
    DWORD            dwCode;                     // +4   M: the parameter code (Util_PackFourCC)
    __int64          nValue;                     // +8

    // Former free functions (R4b2, CGachaFreeParamEntry placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    void CheckEntry(const RefObjItem* pItem);               // rewrite helper
};

C_ASSERT(sizeof(CGachaFreeParamEntry) == 0x10);

// The free parameters of a gacha item (vftable of CGachaFreeParam, ctor 0x48ccd0).
class CGachaFreeParam
{
public:
    CGachaFreeParam()
    {
    }

    // 0x48cd40 (vf00 0x48cd20): the entries are freed.
    virtual ~CGachaFreeParam();

    // CGachaFreeParam::Parse (0x48ce90): the "<...>" parts of a text that contains "[BIIV]" are
    // appended. A sixth part or a second part of one type (of one code for 'M') asserts and is
    // appended anyway. A '<' without its '>' ends the parse (the
    // original starts over and never ends).
    void Parse(const std::string& strDesc);

    std::vector<CGachaFreeParamEntry*> m_vecEntry; // +4
};

C_ASSERT(sizeof(CGachaFreeParam) == 0x14);

// CGachaFreeParam::ParseToken (0x48c9a0): "T:..." into the entry; an unknown type asserts.
void CGachaFreeParam_ParseToken(const std::string& strToken, CGachaFreeParamEntry& entry);
// Util_PackFourCC (0x48ce00): up to 4 characters, right aligned, the first one in the high byte
// ("intv" = 0x696E7476); an empty or longer text asserts.
DWORD Util_PackFourCC(const std::string& str);

// _RefGachaItemSet row (0x9C bytes): RefGachaItemSet::InitMembers 0x5155f0 / dtor 0x497900.
// Column names are not known except the object and its count.
struct RefGachaItemSetRow
{
    RefGachaItemSetRow()
        : Service(0), dw04(0), RefItemID(0), w0C(0), Count(0), dw10(0), b14(0), pFreeParam(NULL)
    {
    }

    ~RefGachaItemSetRow()
    {
        if (pFreeParam)
            delete pFreeParam;
        pFreeParam = NULL;
    }

    BYTE             Service;                    // +0
    DWORD            dw04;                       // +4
    DWORD            RefItemID;                  // +8
    WORD             w0C;                        // +C
    WORD             Count;                      // +E
    DWORD            dw10;                       // +10
    BYTE             b14;                        // +14
    RefParam         Param[4];                   // +18
    CGachaFreeParam* pFreeParam;                 // +98  owned
};

C_ASSERT(FIELD_OFFSET(RefGachaItemSetRow, Param) == 0x18);
C_ASSERT(sizeof(RefGachaItemSetRow) == 0x9C);

// The reader, loader and builder are in RefDataGacha.cpp, which uses two checks of the object
// rows (RefDataObj.h): RefObjItem::IsValidDurabilityOrStack (0x51adc0) and RefObj_IsValidSlotForItem
// (0x51ada0).

// ---------------------------------------------------------------------------------------------
// Monster lists by kind (CRefInstanceGenerator::PostProcessObjCommon)

// ---------------------------------------------------------------------------------------------
// Special item / monster code lists (singletons dword_8a893c / dword_8a8940)

// One code name and the two flag words it adds to an object (0x28 bytes).
struct SpecialCodeEntry
{
    std::string      strCodeName;                // +0
    DWORD            m_dw1C;                     // +1C  not initialised
    DWORD            dwFlag1;                    // +20  ORed into RefObjCommon +0x188
    DWORD            dwFlag2;                    // +24  ORed into RefObjCommon +0x18C
};

C_ASSERT(sizeof(SpecialCodeEntry) == 0x28);

class CSpecialCodeList
{
public:
    // SpecialItemCodeList_CreateInstance (0x4a1f80) / SpecialMonsterCodeList_CreateInstance
    // (0x4a23d0): a second instance asserts.
    static CSpecialCodeList* CreateItemList();
    static CSpecialCodeList* CreateMonsterList();
    // SpecialItemCodeList_Destroy (0x4a2020) / SpecialMonsterCodeList_Destroy (0x4a2470).
    static void DestroyItemList();
    static void DestroyMonsterList();

    static CSpecialCodeList* GetItemList();
    static CSpecialCodeList* GetMonsterList();

    // SpecialItemCodeList_Add (0x4a21e0).
    void Add(const char* pszCodeName, DWORD dwFlag1, DWORD dwFlag2);
    // SpecialItemCodeList_ApplyToItem (0x4a22e0): clears the two flag words of the object, then
    // ORs in the flags of every entry whose code name equals the object's.
    void ApplyToItem(RefObjCommonRow* pObj);
    // SpecialMonsterCodeList_ApplyToChar (0x4a2650): clears the two flag words, then takes the
    // flags of the first entry the object's code name starts with.
    void ApplyToChar(RefObjCommonRow* pObj);

    DWORD                           m_dw00;      // +0
    std::vector<SpecialCodeEntry*>  m_vecEntry;  // +4

private:
    void Clear();
};

C_ASSERT(sizeof(CSpecialCodeList) == 0x14);

// ServerConfigExtraMap_GetInstance (0x4a0e00, the name of the analysis): the function-static
// set of the special item IDs that RefObjItem::Read fills (RefObjItem::RegisterSpecialItem).
stdext::hash_set<int>& RefObjItem_GetSpecialItemIDSet();

// ---------------------------------------------------------------------------------------------
// TypeID tests (bits 1: bionic, 2-4 TID1, 5-6 TID2, 7-10 TID3, 11-15 TID4)

BOOL RefTID_Is_1_2_4(const WORD& wTypeID);           // 0x5199e0  bionic 1/2/4
BOOL RefTID_Is_1_2_5(const WORD& wTypeID);           // 0x519a10  bionic 1/2/5
BOOL RefTID_Is_3_1_13_4(const WORD& wTypeID);        // 0x51dce0
BOOL RefTID_Is_3_3_11_3(const WORD& wTypeID);        // 0x51dd20
BOOL RefTID_Is_3_3_11_7(const WORD& wTypeID);        // 0x51dd60

// ---------------------------------------------------------------------------------------------
// sDataStream: the parameters of an item in "[NAME,...]" form (RefObjItem_ParseDataStreams).
// Parse reads one parameter from strData at *pnPos (the position after the tag) and moves *pnPos
// past it; FALSE (after an assert) when a part is missing.

// sDataStream_ExtractToken (0x655520): skips the spaces at nPos (sDataStream_GetParsePos
// 0x6554f0), then copies the text up to pszDelim into strOut and returns the position after the
// delimiter; -1 when nPos is past the end or there is no delimiter. pszPrefix is searched but
// its position is not used.
int sDataStream_ExtractToken(const std::string& strData, int nPos, const char* pszPrefix,
                             const char* pszDelim, std::string& strOut);

struct sDataStream
{
public:
    enum
    {
        TARGET_A = 0,
        TARGET_P = 1,
    };

    // 0x654bb0.
    sDataStream()
    {
    }

    virtual ~sDataStream()
    {
    }

    virtual BOOL Parse(const std::string& strData, int* pnPos) = 0;

    // sDataStream_ParseTargetAP (0x655650): "A" or "P" into m_nTarget; anything else asserts.
    void ParseTarget(const std::string& strToken);
    // sub_864AA0 (stream in eax; SR_GameServer, chunk 119; ServerCommon\ShardDB.cpp by the
    // address): the status kind of a BCS1 stream by its name: 1 for "INC_INVENTORY_SIZE", 0
    // (asserted) for any other (al).
    BYTE GetStatusKind() const;

    DWORD            m_dw04;                     // +4   the stream tag (UIU1 .. BCS1), set by the
                                                 //      constructor of each stream class
    std::string      m_strName;                  // +8
    int              m_nTarget;                  // +24  TARGET_*, not initialised
};

C_ASSERT(sizeof(sDataStream) == 0x28);

// "[NAME]" (vftable slot 1 0x655690): m_nTarget = TARGET_P.
struct UsedObjectUnLimit : public sDataStream
{
public:
    virtual BOOL Parse(const std::string& strData, int* pnPos);
};

struct UIU : public UsedObjectUnLimit
{
public:
    // 0x654ca0
    UIU()
    {
        m_dw04 = 'UIU1';
    }
};

struct USU : public UsedObjectUnLimit
{
public:
    // 0x654e40
    USU()
    {
        m_dw04 = 'USU1';
    }
};

// "[NAME,VALUE]" (0x655790): m_nTarget = TARGET_P.
struct PSU : public UsedObjectUnLimit
{
public:
    // 0x654f10
    PSU()
    {
        m_dw04 = 'PSU1';
    }

    virtual BOOL Parse(const std::string& strData, int* pnPos);

    int              m_nValue;                   // +28
};

C_ASSERT(sizeof(PSU) == 0x2C);

// "[NAME,A|P,VALUE1,VALUE2]" (0x655910).
struct UsedObjectLimit : public sDataStream
{
public:
    virtual BOOL Parse(const std::string& strData, int* pnPos);

    int              m_nValue1;                  // +28
    int              m_nValue2;                  // +2C
};

C_ASSERT(sizeof(UsedObjectLimit) == 0x30);

struct UIL : public UsedObjectLimit
{
public:
    // 0x654fe0
    UIL()
    {
        m_dw04 = 'UIL1';
    }
};

struct USL : public UsedObjectLimit
{
public:
    // 0x655180
    USL()
    {
        m_dw04 = 'USL1';
    }
};

struct UQL : public UsedObjectLimit
{
public:
    // 0x655250
    UQL()
    {
        m_dw04 = 'UQL1';
    }
};

// "[NAME,A|P,VALUE]" (0x655ac0).
struct BUFF_ITEM : public sDataStream
{
public:
    // 0x655320
    BUFF_ITEM()
    {
        m_dw04 = 'BFI1';
    }

    virtual BOOL Parse(const std::string& strData, int* pnPos);

    int              m_nValue;                   // +28
};

C_ASSERT(sizeof(BUFF_ITEM) == 0x2C);

// "[NAME,A|P,VALUE,V1,V2,V3,V4,V5]" (0x655c40): the five values go into m_vecStatus.
struct BUF_CHARACTER_STATUS : public sDataStream
{
public:
    // 0x6553f0
    BUF_CHARACTER_STATUS()
    {
        m_dw04 = 'BCS1';
    }

    virtual BOOL Parse(const std::string& strData, int* pnPos);

    int              m_nValue;                   // +28
    std::vector<int> m_vecStatus;                // +2C
};

C_ASSERT(sizeof(BUF_CHARACTER_STATUS) == 0x3C);
