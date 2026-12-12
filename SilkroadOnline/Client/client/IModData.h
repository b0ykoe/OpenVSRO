#pragma once

#include <windows.h>
#include <stddef.h>

// IModData (RTTI .?AUIModData@@ — a struct, vftable 0xE0C450, 5 slots). Polymorphic root, no base.
// A small serializable modifier-data payload: a header word plus a 28-byte payload (one float, five
// words and four bytes) that is copied, written to and read from a byte-stream archive.
//
// The archive the serialize/deserialize slots walk is an external byte-writer: a write/read cursor at
// its +0x20 and a buffer-end pointer at its +0x24. Its full type is not part of IModData; modelled here
// as a named struct so the bodies read through fields instead of raw offsets.
struct SModDataArchive
{
    unsigned char _pad00[sizeof(void*) == 8 ? 0x30 : 0x20];   // CJArchiveFm up to m_pCur
    int* cursor;   // +0x20: current write/read position
    int* end;      // +0x24: one-past-the-last writable/readable position
};
C_ASSERT(offsetof(SModDataArchive, cursor) == 0x20);
C_ASSERT(offsetof(SModDataArchive, end)    == 0x24);

struct IModData
{
    // vftable slot 0: scalar deleting destructor (compiler-emitted). The six vptr-reset emissions in
    // the binary (0xC02B30 etc.) are this base destructor inlined at derived teardown sites.
    virtual ~IModData();
    // slot 1 (0xC02B40): empty virtual hook.
    virtual void OnSlot1();
    // slot 2 (0xC5ACE0): copy the 28-byte payload (float + five words + four bytes, NOT the header)
    // from another IModData; returns the last payload byte.
    virtual char CopyPayload(const IModData* src);
    // slot 3 (0xC5C130): append header + payload to the archive, growing it as needed.
    virtual int Serialize(SModDataArchive* ar);
    // slot 4 (0xC5C2A0): read the payload (NOT the header) back from the archive.
    virtual int DeserializePayload(SModDataArchive* ar);

    // The header + payload defaults every modifier constructor writes (inlined into the factory
    // CreateModData 0xC0B460 and the out-of-line derived ctors): no class id yet, value 0.5, word2 the
    // class's default.
    void InitDefaults(unsigned int word2)
    {
        m_header = 0xFFFFFFFF;
        m_value  = 0.5f;
        m_word1  = 1;
        m_word2  = word2;
        m_word3  = 0xFFFFFFFF;
        m_word4  = 1;
        m_word5  = 0;
        m_byte1  = 0;
        m_byte2  = 0;
        m_byte3  = 0;
        m_byte4  = 0;
    }

    unsigned int  m_header;    // +0x04: serialized first, never touched by copy/deserialize
    float         m_value;     // +0x08
    unsigned int  m_word1;     // +0x0C
    unsigned int  m_word2;     // +0x10
    unsigned int  m_word3;     // +0x14
    unsigned int  m_word4;     // +0x18
    unsigned int  m_word5;     // +0x1C
    unsigned char m_byte1;     // +0x20
    unsigned char m_byte2;     // +0x21
    unsigned char m_byte3;     // +0x22
    unsigned char m_byte4;     // +0x23
};

C_ASSERT(offsetof(IModData, m_header) == 0x04);
C_ASSERT(offsetof(IModData, m_value)  == 0x08);
C_ASSERT(offsetof(IModData, m_word1)  == 0x0C);
C_ASSERT(offsetof(IModData, m_word5)  == 0x1C);
C_ASSERT(offsetof(IModData, m_byte1)  == 0x20);
C_ASSERT(offsetof(IModData, m_byte4)  == 0x23);
C_ASSERT(sizeof(IModData) == 0x24);
