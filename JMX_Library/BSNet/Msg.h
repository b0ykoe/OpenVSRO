#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "BSLib/WireCheck.h"

// Network message. One object is both the overlapped I/O request and the packet buffer.
//
// Packet header (6 bytes at the start of the data buffer):
//   +0 WORD  payload size (bits 0-14) | 0x8000 encrypted
//   +2 WORD  opcode (0x4000 request, 0x8000 ack, high nibble = sub type)
//   +4 BYTE  security count
//   +5 BYTE  security crc
//
// Reads normally advance the read cursor. With m_bReadForward == 0 the fixed-size reads take
// their value from the end of the payload instead and shrink the size field.

enum
{
    MSG_HEADER_SIZE      = 6,
    MSG_INLINE_BUF_SIZE  = 4096,
    MSG_SIZE_MASK        = 0x7FFF,
    MSG_ENCRYPTED        = 0x8000,

    MSG_OP_REQ           = 0x4000,
    MSG_OP_ACK           = 0x8000,
};

// BSNET_MSG_EXCEPTIONS: the readers throw CMsgException as in the 2011 library, for code built
// on the 2009 framework of the service manager plugins (ServerControl.dll f847dbbf has the
// classes and throws them from its inlined readers) without the rest of JMX_FRAMEWORK_2011.
#if defined(JMX_FRAMEWORK_2011) || defined(BSNET_MSG_EXCEPTIONS)
// Exceptions of the 2011 library. Nothing catches them by type: a short read in a packet handler
// ends in the __except of the server process message loop like the 2008 access violation (the
// session is closed), but destructors run on the way.
class CInternalException
{
public:
    CInternalException() : m_dw4(0) {}
    virtual ~CInternalException() {}                                            // 0x408120
    virtual const char* GetName() { return "CInternalException"; }              // 0x408190

public:
    DWORD   m_dw4;      // +4
};

C_ASSERT(sizeof(CInternalException) == 8);

// Thrown by the CMsg readers on a short read (AgentServer 0x4693f0..0x469630).
class CMsgException : public CInternalException
{
public:
    CMsgException()                                                             // 0x4081f0
    {
        m_dw4 = 1;
        m_dw8 = 1;
    }
    virtual const char* GetName() { return "CMsgException"; }                   // 0x408150

public:
    DWORD   m_dw8;      // +8
};

C_ASSERT(sizeof(CMsgException) == 0xC);

#define MSG_READ_FAILED() throw CMsgException()
#else
#define MSG_READ_FAILED() BS_CRASH()
#endif

class CMsg
{
public:
    CMsg();
    ~CMsg();

    // Also the pool's init callback, hence the unused parameter.
    void Reset(DWORD dwUnused = 0);

    // header
    WORD GetOpcode() const                { return *m_pOpcode; }
    void SetOpcode(WORD wOpcode)          { *m_pOpcode = wOpcode; }
    BYTE GetCountByte() const             { return *m_pCount; }
    void SetCountByte(BYTE b)             { *m_pCount = b; }
    BYTE GetCrcByte() const               { return *m_pCrc; }
    void SetCrcByte(BYTE b)               { *m_pCrc = b; }
    void SetEncryptFlag()                 { *m_pSize |= MSG_ENCRYPTED; }
    void ClearEncryptFlag()               { *m_pSize &= ~MSG_ENCRYPTED; }
    WORD GetPayloadSize() const           { return *m_pSize & MSG_SIZE_MASK; }
    void SetPayloadSize(WORD wSize);

    WORD GetUnreadSize() const            { return (WORD)(m_wWritePos - m_wReadPos); }
    void SkipRemaining()                  { m_wReadPos = m_wWritePos; }
    WORD GetWritePos() const              { return m_wWritePos; }
    WORD GetReadPos() const;
    CMsg* RestoreSavedReadCursor();
    DWORD GetSessionID() const;
    DWORD GetIoType() const;
    LONG GetRefCount() const;
    CMsg* SetOwner(void* pOwner);
    BYTE* PtrAt(int nOffset);

    // buffers
    void AttachBuffer(BYTE* pBuf, int nCapacity);
    void AllocLargeBuffer(WORD wSize);
    void FreeExtBuffer();

    // raw access; both throw (int)0 on overrun
    void WriteBytes(const void* pSrc, WORD wLen);
    void ReadBytes(void* pDst, WORD wLen);
#ifdef OPENVSRO_WIRE_CHECK
    BS_WIRE_RAW_OVERLOADS(void, WriteBytes, ReadBytes, WORD)
#endif

    // A pointer in a message between two tasks of the same process (overlapped jobs, the image
    // requests of the gateway): 4 bytes in the x86 build as in the original, 8 in the x64 build.
    // Never for a message that leaves the process.
    template <typename T> void WritePointer(T* p)
    {
        WriteBytes((const void*)&p, sizeof(p));
    }

    template <typename T> void ReadPointer(T*& p)
    {
        ReadBytes((void*)&p, sizeof(p));
    }

    // A DWORD of a packet in a pointer-sized variable (the parameters of jobs and events hold
    // an ID or a pointer): 4 bytes in every build.
    void WriteDword(DWORD_PTR dwValue)
    {
        DWORD dw = (DWORD)dwValue;
        WriteBytes((const void*)&dw, 4);
    }

    CMsg& ReadDword(DWORD_PTR& dwValue)
    {
        DWORD dw = 0;
        Read(dw);
        dwValue = dw;
        return *this;
    }

    // CMsg::CopyPayloadFrom (SR_ShardManager 0x41b5a0, not linked by the earlier modules):
    // appends the unread part of pSrc (nMode 1) or its whole payload (other values) and marks
    // pSrc as read. Throws (int)0 when this message has no room.
    void CopyPayloadFrom(CMsg* pSrc, int nMode);

    // BUG(BSNET-002): a short packet crashes the process here and in PopBack (2011: throws
    // CMsgException).
    template <typename T> CMsg& Read(T& v)
    {
        BS_WIRE_TYPE(T);
        if (m_bReadForward)
        {
            if (m_wReadPos + sizeof(T) > m_wWritePos)
                MSG_READ_FAILED();
            v = *(T*)(m_pData + m_wReadPos);
            m_wReadPos += sizeof(T);
        }
        else
        {
            PopBack(v);
        }
        return *this;
    }

    // Forward read that ignores m_bReadForward (SR_ShardManager 0x40aa40 / 0x40b3a0 / 0x41b550,
    // GlobalManager 0x40e2a0, inlined in application code): a short packet asserts and crashes
    // in every framework version (no CMsgException).
    template <typename T> T ReadForwardOnly()
    {
        BS_WIRE_TYPE(T);
        if (m_wReadPos + sizeof(T) > m_wWritePos)
        {
            BSAssertFail();
            BS_CRASH();
        }
        T v = *(T*)(m_pData + m_wReadPos);
        m_wReadPos += sizeof(T);
        return v;
    }

    // Reads from the end of the payload and shrinks the size field.
    template <typename T> void PopBack(T& v)
    {
        BS_WIRE_TYPE(T);
        if (m_wWritePos - MSG_HEADER_SIZE < (int)sizeof(T))
            MSG_READ_FAILED();
        m_wWritePos -= sizeof(T);
        v = *(T*)(m_pData + m_wWritePos);
        SetPayloadSize((WORD)(m_wWritePos - MSG_HEADER_SIZE));
    }

    template <typename T> CMsg& Write(const T& v)
    {
        BS_WIRE_TYPE(T);
        WriteBytes((const void*)&v, sizeof(T));
        return *this;
    }

    template <typename T> CMsg& operator>>(T& v)        { return Read(v); }
    template <typename T> CMsg& operator<<(const T& v)  { return Write(v); }

    // length-prefixed strings (WORD count, no terminator)
    CMsg& operator<<(const char* psz);
    CMsg& operator<<(const wchar_t* psz);
    CMsg& operator<<(const std::string& s);
    CMsg& operator>>(std::string& s);
    CMsg& operator>>(std::wstring& s);

    // The same for strings with another allocator (the launcher's pooled LString), which must
    // not fall into the raw-copy templates above.
    template <typename A>
    CMsg& operator<<(const std::basic_string<char, std::char_traits<char>, A>& s)
    {
        WORD wLen = (WORD)s.size();
        if (wLen + m_wWritePos >= m_nCapacity)
            wLen = (WORD)(m_nCapacity - m_wWritePos - 1);
        WriteBytes(&wLen, 2);
        if (wLen)
            WriteBytes(s.data(), wLen);
        return *this;
    }

    // BUG(BSNET-003): as operator>>(std::string&).
    template <typename A>
    CMsg& operator>>(std::basic_string<char, std::char_traits<char>, A>& s)
    {
        WORD wLen = 0;
        if (!m_bReadForward)
        {
            BSAssertFail();
            return *this;
        }
        ReadBytes(&wLen, 2);
        if (!wLen)
        {
            s.clear();
            return *this;
        }
        if (wLen >= GetUnreadSize())
            wLen = GetUnreadSize();
        s.resize(wLen);
        ReadBytes(&s[0], wLen);
        return *this;
    }

    // "Req:0x%x (%d), %d - %d" description used in logs
    char* FormatDebugString(char* pszOut) const;

public:
    OVERLAPPED      m_Overlapped;       // +0
    DWORD           m_dwIoType;         // +20, 2 after construction
    DWORD           m_dw24;             // +24
    DWORD           m_dw28;             // +28
    DWORD           m_dw32;             // +32, 1 after construction
    WSABUF          m_WsaBuf;           // +36, len set before a send, buf = m_pData
    DWORD           m_dw44;             // +44
    DWORD           m_dw48;             // +48
    BYTE            m_InlineBuf[MSG_INLINE_BUF_SIZE];   // +52
    BYTE*           m_pData;            // +4148 header + payload
    BYTE*           m_pExtBuf;          // +4152 heap buffer for oversized messages
    WORD            m_wReadPos;         // +4156
    WORD            m_wWritePos;        // +4158
    DWORD           m_dw4160;           // +4160
    volatile LONG   m_lRefCount;        // +4164
    DWORD           m_bReadForward;     // +4168
    int             m_nCapacity;        // +4172
    WORD*           m_pOpcode;          // +4176
    WORD*           m_pSize;            // +4180
    BYTE*           m_pCount;           // +4184
    BYTE*           m_pCrc;             // +4188
    DWORD           m_dwSessionID;      // +4192
    void*           m_pOwner;           // +4196
    volatile LONG   m_lInUse;           // +4200 set while handed out by the pool
    sockaddr_in     m_Addr;             // +4204 datagram peer
};

C_ASSERT(sizeof(CMsg) == 0x107C);
C_ASSERT(FIELD_OFFSET(CMsg, m_InlineBuf) == 52);
C_ASSERT(FIELD_OFFSET(CMsg, m_pData) == 4148);
C_ASSERT(FIELD_OFFSET(CMsg, m_wReadPos) == 4156);
C_ASSERT(FIELD_OFFSET(CMsg, m_bReadForward) == 4168);
C_ASSERT(FIELD_OFFSET(CMsg, m_pOpcode) == 4176);
C_ASSERT(FIELD_OFFSET(CMsg, m_dwSessionID) == 4192);
C_ASSERT(FIELD_OFFSET(CMsg, m_Addr) == 4204);
