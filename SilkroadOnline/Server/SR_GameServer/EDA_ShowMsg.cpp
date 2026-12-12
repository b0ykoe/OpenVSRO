#include "SR_GameServer/ED_Job.h"
#include "SR_GameServer/EDA_ShowMsg.h"

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"

// ED_Job.cpp: the jobs of the event daemon and their actions (part 44).

namespace
{

// sub_5229A0 (position in edi, message in esi)
void ReadPos(ED_POS* pPos, CMsg* pMsg)
{
    *pMsg >> pPos->wRegion;
    *pMsg >> pPos->x;
    *pMsg >> pPos->y;
    *pMsg >> pPos->z;
}

// sub_5226B0 (position in eax, message in esi)
void WritePos(const ED_POS* pPos, CMsg* pMsg)
{
    pMsg->WriteBytes(&pPos->wRegion, 2);
    pMsg->WriteBytes(&pPos->x, 4);
    pMsg->WriteBytes(&pPos->y, 4);
    pMsg->WriteBytes(&pPos->z, 4);
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// EDA_SpawnGObj

BOOL EDA_SpawnGObj::Write(CMsg* pMsg)
{
    WritePos(&m_Pos, pMsg);
    pMsg->WriteBytes(&m_byKind, 1);
    pMsg->WriteBytes(&m_by19, 1);
    switch (m_byKind)
    {
    case 0:
        break;
    case 1:
        pMsg->WriteBytes(&m_dw27C, 4);
        pMsg->WriteBytes(&m_by280, 1);
        pMsg->WriteBytes(&m_w282, 2);
        pMsg->WriteBytes(&m_by284, 1);
        return TRUE;
    default:
        BSAssertFail();
        return FALSE;
    }

    pMsg->WriteBytes(&m_dwMode, 4);
    switch (m_dwMode)
    {
    case 0:
        pMsg->WriteBytes(&m_byCount, 1);
        pMsg->WriteBytes(&m_by25, 1);
        pMsg->WriteBytes(&m_by20, 1);
        break;
    case 1:
        pMsg->WriteBytes(&m_byCount, 1);
        for (int i = 0; i < m_byCount; ++i)
        {
            if (!m_adwRefObj[i])
                BSAssertFail();
            pMsg->WriteBytes(&m_adwRefObj[i], 4);
        }
        break;
    default:
        BSAssertFail();
        return FALSE;
    }

    pMsg->WriteBytes(&m_byPosMode, 1);
    if (!m_byPosMode)
        WritePos(&m_Pos2, pMsg);
    pMsg->WriteBytes(&m_by26C, 1);
    pMsg->WriteBytes(&m_w26E, 2);
    // BUG(GS-872): written as one BYTE although Read takes a DWORD.
    BYTE by270 = (BYTE)m_dw270;
    pMsg->WriteBytes(&by270, 1);
    pMsg->WriteBytes(&m_by274, 1);
    pMsg->WriteDword(m_dw278);
    return TRUE;
}

BOOL EDA_SpawnGObj::Read(CMsg* pMsg)
{
    ReadPos(&m_Pos, pMsg);
    *pMsg >> m_byKind;
    *pMsg >> m_by19;
    switch (m_byKind)
    {
    case 0:
        break;
    case 1:
        *pMsg >> m_dw27C;
        *pMsg >> m_by280;
        *pMsg >> m_w282;
        *pMsg >> m_by284;
        return TRUE;
    default:
        BSAssertFail();
        return FALSE;
    }

    *pMsg >> m_dwMode;
    switch (m_dwMode)
    {
    case 0:
        *pMsg >> m_byCount;
        *pMsg >> m_by25;
        *pMsg >> m_by20;
        break;
    case 1:
        *pMsg >> m_byCount;
        if (m_byCount > MAX_REF_OBJ)            // more than the 140 entries of the array
        {
            BSAssertFail();
            return FALSE;
        }
        for (int i = 0; i < m_byCount; ++i)
            *pMsg >> m_adwRefObj[i];
        break;
    default:
        BSAssertFail();
        return FALSE;
    }

    *pMsg >> m_byPosMode;
    if (!m_byPosMode)
        ReadPos(&m_Pos2, pMsg);
    *pMsg >> m_by26C;
    *pMsg >> m_w26E;
    *pMsg >> m_dw270;
    *pMsg >> m_by274;
    pMsg->ReadDword(m_dw278);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// EDA_ShowMsg

EDA_ShowMsg::EDA_ShowMsg()
{
}

BOOL EDA_ShowMsg::Write(CMsg* pMsg)
{
    pMsg->WriteBytes(&m_by08, 1);
    BYTE byCount = (BYTE)m_vecText.size();
    pMsg->WriteBytes(&byCount, 1);
    if (byCount > MAX_TEXT)
        BSAssertFail();
    int nCount = byCount;
    for (int i = 0; i < nCount; ++i)
        *pMsg << m_vecText[i].c_str();
    return TRUE;
}

BOOL EDA_ShowMsg::Read(CMsg* pMsg)
{
    *pMsg >> m_by08;
    int nCount = pMsg->ReadForwardOnly<BYTE>();
    m_vecText.resize(nCount);
    std::string strText;
    for (int i = 0; i < nCount; ++i)
    {
        *pMsg >> strText;
        m_vecText[i].assign(strText, 0, std::string::npos);
    }
    return TRUE;
}
