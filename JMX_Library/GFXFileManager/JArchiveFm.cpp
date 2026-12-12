#include "GFXFileManager/JArchiveFm.h"

#include <stdlib.h>
#include <string.h>

#include "GFXFileManager/GFXFileManager.h"

// sro_client (SRO_CLIENT build, same class: vftable 0xDD2BEC, layout and code as below): destructor
// 0x425D70 (scalar deleting 0x425DB0), the out-of-line inline constructor 0x425E00, Flush 0x40EEC0,
// Read 0x410F90, Refill 0x40EBA0 (the C4 "buffered stream"), Write 0x40EE60 (differs, see Write).

CJArchiveFm::~CJArchiveFm()
{
    Flush();
    if (m_bOwnHandle)
    {
        if (m_hFile != INVALID_HANDLE_VALUE)
        {
            Flush();
            m_pFileManager->Close(m_hFile);
        }
        m_hFile = INVALID_HANDLE_VALUE;
    }
}

void CJArchiveFm::Flush()
{
    if (m_hFile == INVALID_HANDLE_VALUE)
        return;
    BYTE* pCur = m_pCur;
    if (m_bWrite)
    {
        if (pCur != m_abBuffer)
            m_pFileManager->Write(m_hFile, m_abBuffer, (DWORD)(pCur - m_abBuffer), &m_dwWritten);
        m_pCur = m_abBuffer;
    }
    else
    {
        if (m_pEnd != pCur)
            m_pFileManager->Seek(m_hFile, (LONG)(pCur - m_pEnd), FILE_CURRENT);
        m_pCur = m_pEnd;
    }
}

UINT CJArchiveFm::Read(char* pDst, UINT nSize)
{
    UINT nBuffered = (UINT)(m_pEnd - m_pCur);
    if (nSize < nBuffered)
        nBuffered = nSize;
    memcpy(pDst, m_pCur, nBuffered);
    m_pCur += nBuffered;
    pDst += nBuffered;
    UINT nLeft = nSize - nBuffered;
    if (nSize != nBuffered)
    {
        // Whole pages straight into the destination (one call even for none).
        UINT nPages = nLeft - (nLeft & 0xFFF);
        UINT nWant = nPages;
        UINT nGot = 0;
        DWORD dwRead;
        do
        {
            m_pFileManager->Read(m_hFile, pDst, nWant, &dwRead);
            nGot += dwRead;
            pDst += dwRead;
            nWant -= dwRead;
        } while (dwRead && nWant);
        nLeft -= nGot;
        if (nGot == nPages)
        {
            // The rest through the refilled buffer.
            UINT nFill = nLeft;
            if (nLeft <= 0x1000)
                nFill = 0x1000;
            BYTE* pFill = m_abBuffer;
            UINT nFilled = 0;
            do
            {
                m_pFileManager->Read(m_hFile, pFill, nFill, &dwRead);
                nFilled += dwRead;
                pFill += dwRead;
                nFill -= dwRead;
            } while (dwRead && nFill && nFilled < nLeft);
            m_pEnd = m_abBuffer + nFilled;
            m_pCur = m_abBuffer;
            UINT nCopy = nLeft;
            if (nLeft >= nFilled)
                nCopy = nFilled;
            memcpy(pDst, m_abBuffer, nCopy);
            m_pCur += nCopy;
            nLeft -= nCopy;
        }
    }
    return nSize - nLeft;
}

BYTE* CJArchiveFm::Refill(UINT nMissing)
{
    BYTE* pResult = m_pCur;
    int nLeft = (int)(m_pEnd - m_pCur);
    // BUG(GS-2151): nothing is read while the read position is still at the start of the
    // buffer, and the loop stops once the buffered total reaches nMissing (the missing count,
    // not the count the caller needs); the caller then reads past m_pEnd.
    if (m_pCur > m_abBuffer)
    {
        if (nLeft > 0)
        {
            memcpy(m_abBuffer, m_pCur, nLeft);
            m_pCur = m_abBuffer;
            m_pEnd = m_abBuffer + nLeft;
        }
        UINT nBuffered = (UINT)nLeft;
        UINT nRoom = 0x1000 - nLeft;
        BYTE* pFill = m_abBuffer + nLeft;
        DWORD dwRead;
        do
        {
            m_pFileManager->Read(m_hFile, pFill, nRoom, &dwRead);
            pFill += dwRead;
            nBuffered += dwRead;
            nRoom -= dwRead;
        } while (dwRead && nRoom && nBuffered < nMissing);
        m_pCur = m_abBuffer;
        pResult = m_abBuffer + nBuffered;
        m_pEnd = pResult;
    }
    return pResult;
}

// sro_client 0x40EE60 (archive in ecx): the client build writes everything that does not fit
// into the buffer straight to the file in one call (no 4 KB page split, nothing goes back into
// the buffer); abort() when the file manager writes fewer bytes.
void CJArchiveFm::Write(const char* pSrc, UINT_PTR nSize)
{
    UINT_PTR nCopy = (UINT)(m_pEnd - m_pCur);
    if (nSize < nCopy)
        nCopy = (UINT)nSize;
    memcpy(m_pCur, pSrc, nCopy);
    m_pCur += nCopy;
    UINT_PTR nLeft = nSize - nCopy;
    pSrc += nCopy;
#ifdef SRO_CLIENT
    if (nLeft)
    {
        Flush();
        m_pFileManager->Write(m_hFile, pSrc, nLeft, &m_dwWritten);
        if (nLeft != m_dwWritten)
            abort();
    }
#else
    if (nLeft)
    {
        Flush();
        UINT nPages = nLeft - (nLeft & 0xFFF);
        m_pFileManager->Write(m_hFile, pSrc, nPages, &m_dwWritten);
        if (nPages != m_dwWritten)
            abort();
        UINT nRest = nLeft & 0xFFF;
        memcpy(m_pCur, pSrc + nPages, nRest);
        m_pCur += nRest;
    }
#endif
}

DWORD CJArchiveFm::SkipBlock()
{
    int nSize;
    ReadValue(nSize);
    if (!m_bWrite && nSize >= 0 && nSize <= (int)(m_pEnd - m_pCur))
    {
        m_pCur += nSize;
        return (DWORD)(DWORD_PTR)m_pCur;
    }
    Flush();
    return m_pFileManager->Seek(m_hFile, nSize, FILE_CURRENT);
}

CJArchiveFm& CJArchiveFm::ReadString(std::string& str)
{
    UINT nSize;
    ReadValue(nSize);
    if (nSize > str.size())
        str.append(nSize - str.size(), '\0');
    else
        str.erase(nSize);
    char* pData = const_cast<char*>(str.data());
    if (nSize)
        Read(pData, nSize);
    return *this;
}
