#pragma once

#include "ServerFramework/ServerProcess.h"

// The task that watches the billing server of a multi-farm shard (task
// SHARD_TASK_MULTIFARM_BILLING, runtime class 0x781c18).
class CMultifarmBillingServerActivatedChecker : public ServerFramework::CServerProcessBase
{
public:
    BS_DECLARE_DYNCREATE(CMultifarmBillingServerActivatedChecker)              // 0 (0x41c640)

    CMultifarmBillingServerActivatedChecker();                                  // 0x41c650
    virtual ~CMultifarmBillingServerActivatedChecker();                         // 1 (0x41c6b0, 0x41c6d0)

    // vf03 (0x41c720): asks the billing web every 60 s; a dead billing server stops the
    // process on purpose (write to address 0).
    virtual DWORD Run(volatile LONG* pbStop, INT_PTR nIndex);                      // 3
};
