#include "BSLib/Util/FStream.h"

#include <string.h>
#include <strsafe.h>

#include "BSLib/BSDebug.h"

// sub_976200: the positions and the file; the name is left as it is.
CFStream::CFStream()
{
    m_lStart = 0;
    m_lEnd = 0;
    m_lSize = 0;
    m_pFile = NULL;
    m_nWritePos = 0;
    m_nReadPos = 0;
}

// sub_976250
CFStream::~CFStream()
{
    Close();
}

// sub_976260
void CFStream::Close()
{
    if (m_pFile)
    {
        fclose(m_pFile);
        m_pFile = NULL;
    }
    m_lStart = 0;
    m_lEnd = 0;
    m_lSize = 0;
    m_nWritePos = 0;
    m_nReadPos = 0;
    memset(m_szFileName, 0, sizeof(m_szFileName));
}

// sub_9762B0
int CFStream::Open(const char* pszFileName)
{
    Close();
    if (fopen_s(&m_pFile, pszFileName, "rb"))
        return 0;

    // Inlined StringCchCopyA: a name that does not fit fails; the file stays open until the next
    // Close.
    if (FAILED(StringCchCopyA(m_szFileName, sizeof(m_szFileName), pszFileName)))
        return 0;

    m_lStart = ftell(m_pFile);
    fseek(m_pFile, 0, SEEK_END);
    m_lEnd = ftell(m_pFile);
    m_lSize = m_lEnd - m_lStart;
    if (!m_lSize)
    {
        // "Huh? The file size is 0, what do you want to open it for... read it anyway?"
        BSMessageBox(NULL,
                     "\xBF\xC0\xC0\xD7? \xC8\xAD\xC0\xCF \xBB\xE7\xC0\xCC\xC1\xEE\xB0\xA1 "
                     "0\xC0\xCE\xB5\xA5 \xBF\xAD\xBE\xEE\xBC\xAD \xB9\xB9\xC7\xD2\xB6\xF3"
                     "\xB0\xED... \xB9\xB9 \xB1\xD7\xB7\xA1\xB5\xB5 \xC0\xD0\xC0\xBB\xB6\xF3"
                     "\xB0\xED?",
                     "MathLib", 0);
        Close();
        return 0;
    }
    fseek(m_pFile, 0, SEEK_SET);
    return 1;
}

// _fseek_wrap (0x976390)
int CFStream::Seek(long lOffset)
{
    if (!m_pFile)
        return -1;
    return fseek(m_pFile, m_lStart + lOffset, SEEK_SET) == 0 ? 1 : 0;
}

// sub_9763C0: the end test is unsigned (jbe).
size_t CFStream::Read(void* pBuffer, size_t cb)
{
    if (m_nReadPos + cb > (size_t)m_lSize)
    {
        // "File: reading data beyond the file size?"
        return (size_t)BSMessageBox(NULL,
                                    "File \xBB\xE7\xC0\xCC\xC1\xEE \xC3\xCA\xB0\xFA\xC7\xD8\xBC\xAD "
                                    "\xB5\xA5\xC0\xCC\xC5\xCD \xC0\xD0\xC0\xB8\xBD\xC7\xB6\xF3\xB1\xB8?",
                                    "BSO", 0);
    }
    size_t nRead = fread(pBuffer, cb, 1, m_pFile);
    m_nReadPos += cb;
    return nRead;
}
