#include "SR_GameServer/sSpot.h"

#include "BSNet/Msg.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/PoolObject.h"

namespace
{

// The position of a spot as the client gets it: three ints in one 12-byte write (sub_57A8F0,
// stream in esi: one bounds check for the twelve bytes).
struct SPOT_POSITION
{
    int     x;
    int     y;
    int     z;
};

C_ASSERT(sizeof(SPOT_POSITION) == 12);

inline SPOT_POSITION Spot_GetPosition(const sSpot* pSpot)
{
    SPOT_POSITION pos;
    pos.x = (int)pSpot->m_Place.x;
    pos.y = (int)pSpot->m_Place.y;
    pos.z = (int)pSpot->m_Place.z;
    return pos;
}

}  // namespace

// sub_5796C0 (vf00)
void sSpot::Release()
{
    PoolObject_Release(this, "sSpot");
}

// sub_579690
sSpot* sSpot::New()
{
    sSpot* pSpot = PoolObject_Alloc<sSpot>();
#ifdef _WIN64
    static volatile LONG s_nLastID;
    if (pSpot)
        pSpot->m_dwID = (DWORD)InterlockedIncrement(&s_nLastID);
#endif
    return pSpot;
}

// sub_5796A0
void sSpot::Delete(sSpot** pp)
{
    PoolObject_FreePtr(*pp);
}

// sub_57A7C0
void sSpot::WriteToMsg(CMsg* pMsg) const
{
    SPOT_POSITION pos = Spot_GetPosition(this);
    DWORD dwID = GetID();
    pMsg->WriteBytes(&dwID, 4);
    pMsg->WriteBytes(&m_byKind, 1);
    pMsg->WriteBytes(&m_by28, 1);
    pMsg->WriteBytes(&m_Place.wRegionID, 2);
    pMsg->WriteBytes(&pos, 12);
    if (m_byKind & 2)
        pMsg->WriteBytes(&m_dwObjID, 4);
}

// sub_57A860
void sSpot::WriteToStream(CByteStream* pStream) const
{
    SPOT_POSITION pos = Spot_GetPosition(this);
    pStream->Write<DWORD>(GetID())
        .Write<BYTE>(m_byKind)
        .Write<BYTE>(m_by28)
        .Write<WORD>(m_Place.wRegionID)
        .Write<SPOT_POSITION>(pos);
    if (m_byKind & 2)
        pStream->Write<DWORD>(m_dwObjID);
}


// ---------------------------------------------------------------------------------------------
// The pool (initializer 0x579BA0, atexit 0x579C60).

CChunkAllocatorST<sSpot> sSpot::s_Pool(NULL, 0, 500, "sSpot");
