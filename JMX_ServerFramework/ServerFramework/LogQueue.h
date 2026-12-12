#pragma once

#include <windows.h>
#include <stdio.h>

class CMsg;

// Log lines of the server application. LogPrintf (ServerDataExtern.h) packs a line into a
// SERVER_CONTROL_LOG message and posts it to g_hServerIOCP; the loop of the run mode passes it to
// CServerApp::OnControlMsg, which hands it to the application's log receiver (m_pfnLog: the
// server window, the console or the event log) and copies fatal lines to the fatal log file.

// LogQueue_PostToIOCP (0x41d8e0): releases the message when the post fails.
void LogQueue_PostToIOCP(CMsg* pMsg);

// Console_WriteLogLine (0x4538d0): "[level] text" in the level's colour. 0. Not as in the
// original (ServerConsole.cpp): the time in front, also to a redirected output, from any thread,
// and the line is kept for the "log save" command.
int __cdecl Console_WriteLogLine(DWORD dwFlags, const char* pszText);

// Opens "<module dir>\ReportLog_[<service>][<date time>].txt", the file the log of the window
// (CServerFrameWindow::SaveReportLog) or the console is saved to. pszFile: MAX_PATH bytes, gets
// the path. NULL (after an assert) when it cannot be created.
FILE* ReportLog_Create(char* pszFile);

// FatalLog_AppendLine (0x43ea50): appends "date\ttime\ttext" to
// <module dir>\YYYY-MM-DD_FatalLog.txt.
void FatalLog_AppendLine(const char* pszText);

#ifdef JMX_FRAMEWORK_2011
// LogFile_AppendTimestampedLine (AgentServer 0x42b800): formats the text (0x1000 bytes) and
// appends "date\ttime\ttext\r\n" to pszPath (relative to the current directory). False on
// NULL arguments or when a formatting step fails.
bool LogFile_AppendTimestampedLine(const char* pszPath, const char* pszFormat, ...);
#endif
