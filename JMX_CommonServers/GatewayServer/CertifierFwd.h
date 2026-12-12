#pragma once

#include <windows.h>
#include <string>

#include "BSLib/SingletonT.h"
#include "ServerFramework/ServerBody.h"

// What the main process and the application object of GatewayServer use from the
// certification part (user certifier, captcha "IBUV" processes, privileged addresses). That
// part provides the definitions; the shims below stand for the member functions named in their
// comments.

class CTask;
struct CRuntimeClass;

namespace ServerFramework
{
class CServerProcessBase;
}

// One login being certified: sCertifyParam (CertifyParam.h, the certification part), with the
// member names the main process uses.
#include "CertifyParam.h"

// IsPrivilegedIP (0x4100a0): the address (network order) is in the privileged address set.
BOOL IsPrivilegedIP(DWORD dwIP);
// CertParam_Release (0x414410): sCertifyParam::Release, CertifyParam.h.
// RequestIBUVImage (0x407300): asks the IBUV process for a captcha image for the login (0x6321).
// With g_bIBUVEnabled off the login goes on as after the right code (not in the original).
void RequestIBUVImage(ServerFramework::CServerProcessBase* pSender, CERTIFY_PARAM* pParam);
// FALSE with IBUVEnabled "0" in Server.cfg: no image code at the login, ImageTrans.dll is not
// loaded.
extern BOOL g_bIBUVEnabled;
// UserCertifier_InitProcessOverlapPool (0x40de10): the 30 certifier processes
// (GATEWAY_TASK_CERTIFIER_FIRST ...) and the cursor of g_CertifierProcessPool.
bool UserCertifier_InitProcessOverlapPool();

// The captcha classes; singletons of BSLib's CSingletonT.
class CIBUVProcess;                 // 0x53BAF4
class CIBUVIPBlockMgr;              // 0x53BAF0
class CIBUVTemporalCertParamMgr;    // 0x53BAF8

// The captcha classes are used through IBUVProcess.h: &CIBUVProcess::classCIBUVProcess
// (0x4d8f04, the process of task GATEWAY_TASK_IBUV), CIBUVProcess::Initialize (0x4196b0),
// CIBUVIPBlockMgr::SetFailureIPTolerance (0x417cd0), CIBUVTemporalCertParamMgr::Remove (0x41b9a0).

// The CGatewayServer row triggers of the start-up queries (CGatewayServer::OnModuleVersionRow
// 0x404da0, OnPrivilegedIPRow 0x404eb0, OnPrivilegedIPRow2 0x404ef0) are declared in
// GatewayServer.h and also belong to the certification part.
