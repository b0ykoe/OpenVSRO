#pragma once

#include <winsock2.h>
#include <windows.h>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"           // RefObjCommon (CInstanceObj::GetTypeID)
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/GStorageOP.h"
#include <string>
#include "SR_GameServer/BuyBackItem.h"

class CGObjPC;

class CGObjPC;

// Up to 16 64-bit values of a storage update (0x88 bytes).
struct STORAGE_UPDATE_LIST
{
    // The constructor resets it (sub_42FAB0 inlined).
    STORAGE_UPDATE_LIST()
    {
        Reset();
    }
    // sub_42FAB0 (list in eax): the values, then the count, 0.
    void Reset();

    int         nCount;         // +00
    __int64     anValue[16];    // +08
};

C_ASSERT(FIELD_OFFSET(STORAGE_UPDATE_LIST, anValue) == 0x08);

C_ASSERT(sizeof(STORAGE_UPDATE_LIST) == 0x88);

// The description of an inventory / storage operation (0x138 bytes) that the AQ storage jobs
// (AQ_StorageUpdater, AQ_SlotUpdater, AQ_ItemXChanger, ...) and CGObjPC keep and copy
// (0x42CBF0 is the operator=, 0x42DAB0 the copy constructor; both member-wise). Operation
// 0x22 is the buy back (CBuyBackList::BuyBack), 0xFF a failed one. The fields the code of the
// later parts gives no meaning yet have neutral names.
struct STORAGE_UPDATE
{
    typedef std::vector<STORAGE_UPDATE> SubVector;

    // sub_42F9F0: the members, then Reset.
    STORAGE_UPDATE();
    // sub_42F910: the sub-operations are cleared before the members go.
    ~STORAGE_UPDATE();

    // sub_42FAE0: every field but +60, the two vectors +64 / +74 and the string +11C.
    void Reset();

    BYTE                m_byOperation;  // +00 0xFF after Reset
    BYTE                m_byMoveType;   // +01 6 after Reset
    BYTE                m_by02;         // +02
    BYTE                m_bySrcSlot;    // +03
    BYTE                m_bySlot;       // +04
    WORD                m_wCount;       // +06
    BYTE                m_by08;         // +08
    DWORD               m_dw0C;         // +0C
    BYTE                m_byIndex;      // +10
    WORD                m_w12;          // +12
    BYTE                m_by14;         // +14
    SubVector           m_vecSub;       // +18
    CGObjPC*            m_pPC;          // +28
    CGObjPC*            m_pPC2;         // +2C
    DWORD               m_dw30;         // +30
    DWORD               m_dwOwnerID;    // +34
    DWORD_PTR           m_adwParam[6];  // +38
    __int64             m_nValue;       // +50
    __int64             m_nItemSerial;  // +58
    DWORD_PTR           m_dwPackageOrder; // +60
    std::vector<BYTE>   m_vec64;        // +64
    std::vector<DWORD>  m_vec74;        // +74
    STORAGE_UPDATE_LIST m_List;         // +88
    DWORD               m_dwGuildID;    // +110
    DWORD               m_dw114;        // +114
    DWORD               m_dw118;        // +118
    std::string         m_str11C;       // +11C
    WORD Post();
    const RefPrice& GetPrice() const;
    // sub_4D8BF0 (__thiscall on the message; CGObjPC::vf386, CGObjCOS_Pet::vf386): the storage
    // operation request: the operation byte, the fields of the operation (a table of the 44 cases),
    // then the gold amount clamped (0x0A / 0x18: 100000000, else 1000000000) into the price block.
    void Read(CMsg* pMsg);
    // sub_4F76E0 (message in eax; update, mode pushed; CGObjPC::vf386, sub_4DF6B0, sub_4E6980,
    // sub_4E9480, sub_4EC340): the operation byte, the gold amount clamped into the price block
    // (0x0A / 0x18: 100000000, else 1000000000), then the fields of the operation. nMode 1 writes
    // the answer form of some operations (the moved stacks, the slot lists), any other value the
    // request form. An unknown operation is asserted.
    void Write(CMsg* pMsg, int nMode);
};

C_ASSERT(FIELD_OFFSET(STORAGE_UPDATE, m_vecSub) == 0x18);

C_ASSERT(FIELD_OFFSET(STORAGE_UPDATE, m_pPC) == 0x28);

C_ASSERT(FIELD_OFFSET(STORAGE_UPDATE, m_nValue) == 0x50);

C_ASSERT(FIELD_OFFSET(STORAGE_UPDATE, m_vec64) == 0x64);

C_ASSERT(FIELD_OFFSET(STORAGE_UPDATE, m_vec74) == 0x74);

C_ASSERT(FIELD_OFFSET(STORAGE_UPDATE, m_List) == 0x88);

C_ASSERT(FIELD_OFFSET(STORAGE_UPDATE, m_dwGuildID) == 0x110);

C_ASSERT(FIELD_OFFSET(STORAGE_UPDATE, m_str11C) == 0x11C);

C_ASSERT(sizeof(STORAGE_UPDATE) == 0x138);

class CMsg;

class CGItem;

class CByteStream;

// The items a player can buy back (a member of CGObjPC, at most 5; the oldest goes first).
class CBuyBackList
{
public:
    typedef std::vector<CBuyBackItem> ItemVector;

    enum { MAX_ITEMS = 5 };

    CBuyBackList();                             // sub_42A900
    ~CBuyBackList();                            // sub_42A960

    // sub_42A9E0 (list in eax; thunk of sub_42B290)
    void Clear()                                { m_vecItems.clear(); }

    // sub_42AF00 (item in ecx): keeps the sold item (count, price, value); the oldest is dropped
    // when the list is full. The new count, 0xFF when the item was refused.
    BYTE Add(CInstanceItem* pItem, __int64 nPrice, short nCount, __int64 nValue);
    // sub_42AAE0 (list in ecx, player in edx): the 0x7034 buy back of the item whose index the
    // packet holds. 1 on success, otherwise the error code.
    WORD BuyBack(CGObjPC* pPC, CMsg* pMsg);

    // sub_42A9F0 (list in esi; CGObjPC slot 292): count and items.
    void Write(CMsg* pMsg);
    // sub_42AA80 (packet in eax, list in ebx; CGObjPC slot 291)
    void Read(CMsg* pMsg);

private:
    // sub_42ADE0 (packet in edi, list in esi)
    void ReadItem(CMsg* pMsg);

public:
    ItemVector  m_vecItems;     // +00
};

C_ASSERT(sizeof(CBuyBackList) == 0x10);

// ---------------------------------------------------------------------------------------------
// Provided by the item part (0x846280 is not in GS7)

// sub_846280 (item in eax; stream, mode): the parts of an item after its columns. Its call in
// CInstanceItem slot 10 (0x42E230) shows it is CInstanceItem::WriteBindingOptions
// (SR_ShardManager 0x637980, private in ServerCommon).
// InstanceItem_WriteExtra: CInstanceItem::WriteBindingOptions (sub_846280; LINKGAP pass 3).

// ---------------------------------------------------------------------------------------------
// The storage update of an inventory operation (0x22: buy back) goes to an AQ_StorageUpdater
// (AQStorageUpdater.h: sub_459E20 is AQ_StorageUpdater::Alloc, slot 3 ReturnToPool).

// Defined by GS35: sub_4E7350 (job in eax, 1) posts the job (FALSE on failure).
class AQ_Base;

BOOL GameDBJob_Post(AQ_Base* pJob, int nOne);

// ---------------------------------------------------------------------------------------------
// Defined by GS34 / GS41 (CGObjPC), GS20 (CGObjFactory) and the inventory part

// The inventory of a player (+0x1C10).
// sub_4B8260 (CGStorage::FindFirstEmptySlot) / sub_4B81E0 (CGStorage::RemoveItem with an
// update): CGStorage::FindFirstEmptySlot / CGStorage::RemoveItemByUpdate, GStorageOP.h.
// sub_4B7E90 (CGStorage::SetItem): CGStorage::SetItem, GStorage.h.

// sub_489730 (source in ecx; factory, the first DWORD of the position, 0, 0, 1): a new item
// object, NULL on failure.
class CGObjFactory;

// The out-of-line helpers of the game server around the item records. The class code of
// CInstanceItem (slots 3 / 5 / 8 / 10 / 11 0x42EFE0 / 0x42EE70 / 0x42E890 / 0x42E230 /
// 0x42E060), CDBRecord (ctor 0x42F8B0, dtor 0x42F720, slot 7 0x42EDE0) and CInstanceObj (ctor
// 0x42F850) is the shared one of ServerCommon. The column setters of the item (0x42FD00 ID64,
// 0x42EC60 RefItemID, 0x42FBE0 OptLevel, 0x42FB80 Variance, 0x42FC10 Data, 0x42FC40
// CreaterName, 0x42EC80 MagParamNum) are CInstanceItem::SetColumn; the checks of
// the item type (0x42FDF0 3-1, 0x42FDA0 3-2, 0x42FE80 3-3) are InstanceItem_IsTypeID.

// sub_42F7E0 (object in edi): the TypeID of the reference object (asserts that it is
// resolved; the original returns it through a pointer).
inline WORD CInstanceObj::GetTypeID() const
{
    if (!m_pRefObj)
        BSAssertFail();
    return m_pRefObj->GetTypeID();
}

// CInstanceItem::SetMagParam (sub_42ECB0): ServerCommon\InstanceRecords.h.

// sub_42F770 (record in esi): a new record of the record's table with the columns copied
// (slot 8); NULL when the table description has no table.
CDBRecord* DBRecord_Clone(CDBRecord* pRecord);

class CMsg;

class CStreamBuffer;

// The byte stream of the game server that works on the buffer of another object: a packet
// (the constructor below) or a data buffer such as the one of g_PCDataStream (0xCD3A80, whose
// +14 is the buffer object 0xC66A00). The game server's stream is 0x18 bytes: the source
// object follows the CByteStream part. The positions are those of the packet's buffer, header
// included.
class CMsgStream : public CByteStream
{
public:
    // sub_42C8F0 (stream in edi, packet in esi): the stream reads / writes the packet's buffer
    // (asserts a packet without capacity and takes its buffer anyway).
    explicit CMsgStream(CMsg* pMsg);
    // Rewrite helper for the global g_PCDataStream (0xCD3A80, zero-filled .bss in the original
    // without an initializer or destructor): everything 0.
    CMsgStream()
    {
        m_nReadPos = 0;
        m_nWritePos = 0;
        m_dw08 = 0;
        m_nCapacity = 0;
        m_pBuffer = NULL;
        m_pSource = NULL;
    }
    // 0x42F7D0 (inlined at every use): asserts that the stream gave the buffer back.
    ~CMsgStream()
    {
        if (m_pBuffer)
            BSAssertFail();
    }

    // sub_42C820 (packet in eax, stream in esi): the positions go back to the packet (only
    // values from 6 to its capacity), the size of its header follows the write position, and
    // the stream lets everything go.
    void Detach(CMsg* pMsg);

    // sub_4CBDE0 (stream in edi, buffer in esi; CGObjPC::vf391): the stream works on the data
    // buffer (its read position +8, size +C, capacity +10; asserts a buffer without capacity
    // and takes its data anyway).
    void AttachBuffer(CStreamBuffer* pBuffer);
    // sub_4CBE20 (buffer in ebx, stream in esi; CGObjPC::vf391, sub_5C8D40): the positions go
    // back to the buffer (a size out of 0 .. capacity - 1 is asserted and stored anyway), and the
    // stream lets everything go.
    void DetachBuffer(CStreamBuffer* pBuffer);

public:
    void*   m_pSource;      // +14 the packet / buffer object
};

C_ASSERT(FIELD_OFFSET(CMsgStream, m_pSource) == 0x14);

C_ASSERT(sizeof(CMsgStream) == 0x18);
