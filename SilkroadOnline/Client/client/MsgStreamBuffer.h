#pragma once

#include <windows.h>

#include "EngineCommon/MemPool.h"
#include "BSLib/PoolStl.h"          // LString
#include "BSLib/WireCheck.h"

// CMsgStreamBuffer (RTTI .?AVCMsgStreamBuffer@@, vftable 0xD831E4: scalar deleting destructor only).
// A message payload held as a chain of fixed 4096-byte nodes drawn from the "MSG001" pool
// (CMemPool<0x4d53473030310000, CMsgStreamBuffer::SMsgStreamNode, 20, 1>, the global g_poolMsgStreamNode
// = 0xEECD98). It serves both reading (R the read offset) and writing (W the written length); the single
// current node is shared by both. The allocation size 0x1C is established by the constructors; +0D..+0F
// and +1A..+1B stay untouched (do not assume they are initialized). Member names ours.
class CMsgStreamBuffer
{
public:
    // Nested node of the MSG001 pool. 0x1008 bytes; the two-DWORD pool item header precedes it.
    struct SMsgStreamNode
    {
        SMsgStreamNode* pNext;      // +0000 next node, NULL at the tail
        BYTE            abData[0x1000]; // +0004 inline byte storage
        void*           pData;      // +1004 active data pointer (abData, or a borrowed source slice)
    };

    // 0x508F90: one empty node from the pool, mode 0, R/W 0, message ID 0.
    CMsgStreamBuffer();
    // 0x53CEA0: as the default constructor, with the message ID.
    CMsgStreamBuffer(WORD wMsgID);
    // 0x833030: ceil(nSize / 4096) nodes (at least one). bCopy copies the data into the nodes
    // (mode 0); otherwise each node borrows a source slice (mode 2). W = nSize.
    CMsgStreamBuffer(WORD wMsgID, const void* pData, int nSize, int bCopy);
    // 0x5097A0 (scalar deleting 0x509870): assert fully read, then return every node to the pool.
    virtual ~CMsgStreamBuffer();                                                // 0

public:
    // The mode switches the original inlines around WriteBytes / ReadBytes (no address): entering
    // write mode rewinds the current node to the head and clears W; entering read mode rewinds it and
    // clears R. Nothing happens when the stream is already in that mode.
    void BeginWrite()
    {
        if (m_nMode != 1)
        {
            m_nMode = 1;
            m_pCur = m_pHead;
            m_nWritten = 0;
        }
    }
    void BeginRead()
    {
        if (m_nMode != 0)
        {
            m_nMode = 0;
            m_pCur = m_pHead;
            m_nRead = 0;
        }
    }

    // Rewind both offsets to the head without changing the mode (inlined by the chunk handlers of
    // CNetProcessIn, e.g. 0x8A6580, before BeginWrite).
    void ResetCursors()
    {
        m_pCur = m_pHead;
        m_nRead = 0;
        m_nWritten = 0;
    }

    // 0x4F7220: read nSize bytes into pDest (NULL skips them), advancing R across nodes. Returns
    // nSize on the accepted path, 0 after an overflow assert. A non-positive size returns it unchanged.
    int ReadBytes(void* pDest, int nSize);
    // 0x508FE0: write nSize bytes from pSrc (NULL reserves without copying), growing the chain and
    // advancing the current node. Returns a pointer/scratch residue (no bytes-written contract).
    void* WriteBytes(const void* pSrc, int nSize);
#ifdef OPENVSRO_WIRE_CHECK
    template <class T> void* WriteBytes(const T* pSrc, int nSize)
    {
        BS_WIRE_TYPE(T);
        return WriteBytes((const void*)pSrc, nSize);
    }
    template <class T> int ReadBytes(T* pDest, int nSize)
    {
        BS_WIRE_TYPE(T);
        return ReadBytes((void*)pDest, nSize);
    }
#endif
    // 0x833380: read every unread byte of pSrc (its W - R) and write it into this stream, 4096 at a time.
    void* AppendRemaining(CMsgStreamBuffer* pSrc);
    // 0x4F7180: log the whole written payload as 16-byte hex lines. Restores R but not the current node.
    int DumpContents();
    // 0x5061C0: if R != W, dump the stream, assert, and set R = W.
    int CheckFullyRead();

    // The packet readers of the payload (out-of-line copies 0x4F7460 <BYTE> and 0x4F74C0 <DWORD>;
    // the other sizes are inlined): ReadBytes(&value, sizeof(T)).
    template <class T>
    CMsgStreamBuffer& operator>>(T& value)
    {
        BS_WIRE_TYPE(T);
        ReadBytes((void*)&value, sizeof(T));
        return *this;
    }
    // 0x4F7A70: a narrow string with a 16-bit length: the length, then that many bytes into str
    // (resized to the length).
    CMsgStreamBuffer& operator>>(LString& str);
    // 0x5B5E50 (a copy next to its user, CNIFGuildWnd): a wide string with a 16-bit character count:
    // the count, then that many characters into str (resized to the count).
    CMsgStreamBuffer& operator>>(LWString& str);

    // The packet writers (out-of-line copy 0x509560 <DWORD>; the other sizes are inlined):
    // WriteBytes(&value, sizeof(T)).
    template <class T>
    CMsgStreamBuffer& operator<<(const T& value)
    {
        BS_WIRE_TYPE(T);
        WriteBytes((const void*)&value, sizeof(T));
        return *this;
    }
    // 0x53D8C0: a narrow string with a 16-bit length: the length, then that many bytes of str.
    CMsgStreamBuffer& operator<<(const LString& str);
    // 0x53D880: the zero-terminated psz with a 16-bit length (lstrlenA).
    CMsgStreamBuffer& WriteString(const char* psz);
    // 0x8631E0: the zero-terminated wide psz with a 16-bit character count (wcslen), then its characters.
    CMsgStreamBuffer& WriteWideString(const wchar_t* psz);

private:
    // The pool allocation shared by every constructor and WriteBytes: one node with its pData set
    // to its own inline buffer (NULL on a failed allocation).
    static SMsgStreamNode* AllocNode();

public:
    int             m_nRead;        // +04 R, signed read offset
    int             m_nWritten;     // +08 W, signed written/data length
    BYTE            m_nMode;        // +0C 0 read, 1 write, 2 borrowed-input read
    SMsgStreamNode* m_pHead;        // +10 first node
    SMsgStreamNode* m_pCur;         // +14 current node (read and write share it)
    WORD            m_wMsgID;       // +18 message ID
};

C_ASSERT(sizeof(CMsgStreamBuffer::SMsgStreamNode) == 0x1008);
C_ASSERT(FIELD_OFFSET(CMsgStreamBuffer::SMsgStreamNode, pData) == 0x1004);
C_ASSERT(FIELD_OFFSET(CMsgStreamBuffer, m_nWritten) == 0x08);
C_ASSERT(FIELD_OFFSET(CMsgStreamBuffer, m_nMode) == 0x0C);
C_ASSERT(FIELD_OFFSET(CMsgStreamBuffer, m_pHead) == 0x10);
C_ASSERT(FIELD_OFFSET(CMsgStreamBuffer, m_pCur) == 0x14);
C_ASSERT(FIELD_OFFSET(CMsgStreamBuffer, m_wMsgID) == 0x18);

// 0xEECD98: the one MSG001 pool instance the stream nodes come from.
extern CMemPool<0x4d53473030310000ui64, CMsgStreamBuffer::SMsgStreamNode, 20, 1> g_poolMsgStreamNode;
