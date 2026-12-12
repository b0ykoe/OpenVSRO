#pragma once
#include <windows.h>
#include <string.h>
#include "BSLib/BSDebug.h"
#include "SR_GameServer/EventHandlers.h"

// The argument the game objects fire their events with (on the stack of CGame::RemoveObject,
// CGObj slots 172 and 217; 0x94 bytes, the vftable is CEventArg's): the values are packed into a
// 0x80-byte buffer. A write past the capacity or into a locked
// argument asserts and is done anyway.
class CGameEventArg : public CEventArg
{
public:
    CGameEventArg()
        : m_bWritten(0), m_bLocked(0), m_dwPos(0), m_dwCapacity(0x80), m_dwSize(0)
    {
        memset(m_abData, 0, sizeof(m_abData));
    }

    // The place a value of nSize bytes takes. x86: its size, as in the original. x64: always a
    // pointer's, so that a handler may skip an object with a DWORD it does not use; every value is
    // read by one Read as it was written by one Write.
    static DWORD SlotSize(size_t nSize)
    {
#ifdef _WIN64
        return (DWORD)((nSize + sizeof(void*) - 1) & ~(sizeof(void*) - 1));
#else
        return (DWORD)nSize;
#endif
    }

    void WriteDWORD(DWORD dwValue)
    {
        WriteValue(&dwValue, sizeof(dwValue));
    }

    // An object the handlers get (the original: its address as a DWORD).
    void WritePtr(const void* pObject)
    {
        WriteValue(&pObject, sizeof(pObject));
    }

    void WriteBYTE(BYTE byValue)
    {
        WriteValue(&byValue, sizeof(byValue));
    }

    void WriteValue(const void* pValue, size_t nSize)
    {
        if (m_dwPos + SlotSize(nSize) > m_dwCapacity)
            BSAssertFail();
        if (m_bLocked == 1)
            BSAssertFail();
        m_bWritten = 1;
        memcpy(m_abData + m_dwPos, pValue, nSize);
        m_dwPos += SlotSize(nSize);
        m_dwSize += SlotSize(nSize);
    }

    // sub_4C0D10 (size in edi, argument in esi; the event handlers): the next nSize bytes. The
    // first read rewinds the written argument and locks it; an unwritten argument asserts and
    // reads nothing, a read past the capacity asserts and crashes.
    void Read(void* pDst, size_t nSize)
    {
        if (!m_bWritten)
        {
            BSAssertFail();
            return;
        }
        if (!m_bLocked)
        {
            m_dwPos = 0;
            m_bLocked = 1;
        }
        // Checked after the rewind of the first read (the binary checks before it and asserts
        // on every first read).
        if (m_dwPos + nSize > m_dwSize)
            BSAssertFail();
        if (m_dwPos + nSize > m_dwCapacity)
        {
            BSAssertFail();
            BS_CRASH();
        }
        memcpy(pDst, m_abData + m_dwPos, nSize);
        m_dwPos += SlotSize(nSize);
    }

    BYTE    m_bWritten;             // +04
    BYTE    m_bLocked;              // +05
    BYTE    m_abData[0x80];         // +06
    DWORD   m_dwPos;                // +88
    DWORD   m_dwCapacity;           // +8C
    DWORD   m_dwSize;               // +90
};

C_ASSERT(FIELD_OFFSET(CGameEventArg, m_abData) == 0x06);

C_ASSERT(FIELD_OFFSET(CGameEventArg, m_dwPos) == 0x88);

C_ASSERT(sizeof(CGameEventArg) == 0x94);
