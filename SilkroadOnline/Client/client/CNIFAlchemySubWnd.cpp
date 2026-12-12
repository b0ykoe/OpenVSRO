#include "CNIFAlchemySubWnd.h"
#include "CIFWnd.h"
#include "CIFSlotWithHelp.h"
#include "CNIFGauge.h"
#include "CIFSlotWithHelpEx.h"                // CIFSlotWithHelpEx host of an item slot
#include "SGWndRuntimeClass.h"
#include "EngineCommon/MemPoolManager.h"        // MemCacheAlloc / MemCacheFree
#include <new>                                  // placement new

// --- runtime-class record (built by the unported class-registration code) ---
// 0x00EE84E8: "CNIFAlchemySubWnd", sizeof 0x360, base CNIFWnd (registered at 0xD67090).
SGWndRuntimeClass g_CNIFAlchemySubWndRuntimeClass("CNIFAlchemySubWnd", CNIFAlchemySubWnd::CreateObject,
                                                  CNIFAlchemySubWnd::DestroyObject, &g_CNIFWndRuntimeClass,
                                                  sizeof(CNIFAlchemySubWnd), 0);

// 0xD8ECEC: the CNIFAlchemySubWnd message map, walked by CObjChild::DispatchMessageToHandlers.
BEGIN_MSGMAP(CNIFAlchemySubWnd, CNIFWnd)
    MSGMAP_ENTRY(0x8065, 0x0, 0, 0, MSGSIG_V_WPARAM_LPARAM, CNIFAlchemySubWnd::OnBindControls)   // 0x591670
END_MSGMAP()

namespace
{
    // Control 18 hosts a CIF label after its CNIFWnd part (its class is not identified).
    struct SNIFCIFLabelHostView : public CNIFWnd
    {
        CIFWnd*  pLabel;                // +0x348 the hosted label
    };
    C_ASSERT(sizeof(CNIFWnd) == 0x348);
}

// 0x59E800
CNIFAlchemySubWnd::CNIFAlchemySubWnd()   // : CNIFWnd() (0x46C3D0)
{
}

// 0x59E630: the slot-host map frees itself; then ~CNIFWnd (0x46C690).
CNIFAlchemySubWnd::~CNIFAlchemySubWnd()
{
}

// 0x59E890
CNIFAlchemySubWnd* CNIFAlchemySubWnd::CreateObject()
{
    void* pBlock = MemCacheAlloc(sizeof(CNIFAlchemySubWnd));
    if ( !pBlock )
        return NULL;
    return new (pBlock) CNIFAlchemySubWnd();
}

// 0x5912C0
void CNIFAlchemySubWnd::DestroyObject(CNIFAlchemySubWnd* pObject)
{
    // The original calls the scalar deleting destructor (slot 2) with flags 1.
    if ( pObject )
    {
        pObject->~CNIFAlchemySubWnd();
        MemCacheFree(pObject);
    }
}

// slot 0 (0x59E6D0)
void* CNIFAlchemySubWnd::GetClassMetadataAddress()
{
    return &g_CNIFAlchemySubWndRuntimeClass;
}

// slot 1 (0x59E6F0): the dword at record+0x0C (0xEE84F4).
int CNIFAlchemySubWnd::GetClassMetadataValue()
{
    return (int)g_CNIFAlchemySubWndRuntimeClass.pParent;
}

// slot 3 (0x591660)
void* CNIFAlchemySubWnd::GetSharedDispatchMetadata()
{
    return &g_CNIFAlchemySubWndMessageMap;
}

// 0x591670
int CNIFAlchemySubWnd::OnBindControls(const int* /*pInfo*/, const void* /*pArgument*/)
{
    m_pHelpHost = static_cast<CNIFWnd*>(FindChildById(CONTROL_HELP_HOST));
    m_pHelpLabel = static_cast<SNIFCIFLabelHostView*>(m_pHelpHost)->pLabel;
    m_pGauge = static_cast<CNIFGauge*>(FindChildById(CONTROL_GAUGE));
    return 1;
}

// 0x592810
void CNIFAlchemySubWnd::SetHelpText(const LWString& strText)
{
    m_pHelpLabel->SetText(strText.c_str());
}

CIFSlotWithHelp* CNIFAlchemySubWnd::GetSlot(BYTE byIndex)
{
    return static_cast<CIFSlotWithHelpEx*>(m_mapSlotHosts[byIndex])->m_pSlot;
}
