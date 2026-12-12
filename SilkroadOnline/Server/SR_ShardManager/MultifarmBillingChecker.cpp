#include "SR_ShardManager/MultifarmBillingChecker.h"

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_ShardManager/ShardExtern.h"
#include "SR_ShardManager/CgiCallForMuiltiFarmMgr.h"

BS_IMPLEMENT_DYNCREATE(CMultifarmBillingServerActivatedChecker,
                       &ServerFramework::CServerProcessBase::classCServerProcessBase)

CMultifarmBillingServerActivatedChecker::CMultifarmBillingServerActivatedChecker()
{
}

CMultifarmBillingServerActivatedChecker::~CMultifarmBillingServerActivatedChecker()
{
}

DWORD CMultifarmBillingServerActivatedChecker::Run(volatile LONG* pbStop, INT_PTR)
{
    if (*pbStop)
        return 0;
    for (;;)
    {
        if (!g_pCgiCallForMuiltiFarmMgr)
            BSAssertFail();
        if (!g_pCgiCallForMuiltiFarmMgr->CheckBillingServerState())
        {
            LogPrintf(0x2000001, "BillingServer is Dead!!");
            // The original stops the shard manager with an access violation.
            *(volatile BYTE*)0 = 0x7B;
            break;
        }
        Sleep(60000);
        if (*pbStop)
            break;
    }
    LogPrintf(0x2000000, "CMultifarmBillingServerActivatedChecker Thread Closed!");
    return 0;
}
