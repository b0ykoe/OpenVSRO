#pragma once

#include <windows.h>

// Not in the originals (they have an unused console run mode, CServerApp::RunConsoleMode): the
// servers without a window. CServerApp::Startup chooses the mode: the command line switch
// -window / -console, else Server.cfg ServerUI "window" / "console" ("common" block or the
// module's own, the last one counts), else the window. A NO_UI build has no window at all.
//
// In console mode
// - the log goes to standard output when that is a file or a pipe, otherwise to a console window
//   (the one the program has, or its own new one);
// - the commands of the server window are lines read from standard input (ServerConsole_OnCommand,
//   "help" lists them);
// - Ctrl+C, the command "quit" and the stop request of MachineManager (ServerStop_Request) end
//   the server in the same orderly way as closing the window;
// - no message box or assert dialog appears: its text is logged (BSMessageBox).

enum SERVER_UI
{
    SERVER_UI_DEFAULT = 0,      // nothing said: the window
    SERVER_UI_WINDOW,
    SERVER_UI_CONSOLE,
};

// Mode named by a word ("window" / "console", any case), SERVER_UI_DEFAULT for any other.
SERVER_UI ServerUI_FromName(const char* pszName);
// The last -window / -console (also /window, --window) of the command line.
SERVER_UI ServerUI_FromCommandLine(const char* pszCmdLine);

// Opens the output and turns message boxes into log lines (BSDebugSetHeadless). False when there
// is neither a redirected output nor a console.
bool ServerConsole_Open();
// Starts reading commands; each line is posted to g_hServerIOCP with SERVER_CONSOLE_COMMAND_KEY.
void ServerConsole_StartInput();
// Runs and frees a posted command (on the thread of the server loop, like the window commands).
void ServerConsole_OnCommand(LPOVERLAPPED pCommand);
// The server has stopped: the last line, and the waiting console control handler returns.
void ServerConsole_Close(bool bSuccess);

// Completion key of a command line; the log and control messages use others (LogQueue_PostToIOCP,
// CServerApp::OnControlMsg).
enum { SERVER_CONSOLE_COMMAND_KEY = 0x434D44 };

// Stop request from another process, for servers in either mode: a manual-reset event named after
// the process ID. MachineManager uses it instead of WM_CLOSE (which a server without a window
// never gets) and works with one process instead of a window title.
//
// ServerStop_Listen: the event exists from now on; once it is set CServerApp::PostQuit runs.
void ServerStop_Listen();
void ServerStop_EndListen();
// Asks the process to stop. False when it has no such event (an original server, or one that is
// still starting).
bool ServerStop_Request(DWORD dwProcessID);
