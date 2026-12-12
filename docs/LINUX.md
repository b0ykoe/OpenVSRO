# What still ties the servers to Windows

Nothing here runs on Linux yet. This is the inventory for a port, taken from the build without
window code:

```
build.cmd NO_UI=1 servers gameserver gfxfilemanager
```

That build (`build\noui\bin`) is the starting point. It has no window, dialog, GDI, shell or
common control code; its imports are KERNEL32, WS2_32, IPHLPAPI, ole32 and, where the module needs
them, ODBC32, WININET, SHLWAPI, ADVAPI32 and pdh. The lists below come from the undefined symbols
of its object files.

Wine may run these exes as they are. That was not tried.

## What NO_UI already removed

| Removed | Replaced by |
|---|---|
| Server window, log list, monitor and architecture view, menus | `ServerFramework\ServerConsole.cpp`: log on standard output, the commands `status`, `servers`, `dump`, `log`, `suspected`, `reload`, `quit` |
| `ServerFrameworkRes.dll` | not loaded |
| Message boxes and assertion dialogs | `BSMessageBox` (`BSLib\BSDebug.cpp`) writes them to the log |
| `WM_CLOSE` / `FindWindow` to stop a server | a named event, `ServerStop_Request` |
| NT service commands (`NTService.cpp`, never called by the originals) | left out |
| The game server's map view (`DisplayWindow.cpp`) | left out |
| The file dialog of `GFXFileManager.dll` | left out, `ShowFileDialog` answers FALSE |

## The large items

1. **The network engine** (`JMX_Library\BSNet`). Built on completion ports and overlapped sockets
   (`Proactor.cpp`, `PeerProcess.cpp`, `SockStream.cpp`, `SockListener.cpp`, `SockDatagram.cpp`,
   `SockSystem.cpp`: `AcceptEx`, `WSARecv`, `WSASend`, `WSAIoctl`, `WSAWaitForMultipleEvents`).
   Windows hands back a finished read; epoll only reports that a read is possible. Either
   `io_uring`, which has the same completion model, or a reactor on `epoll` that does the read and
   then calls the same completion functions. Everything above `CProactor` only sees `CMsg`
   objects and can stay.
2. **The completion port as a message queue.** The framework and the game server post `CMsg`
   pointers to a port as their main loop (`ServerApp.cpp`, `LogQueue.cpp`, `ServerFramework.cpp`,
   `ServerConsole.cpp`, `GlobalManager\IOCP.cpp`). A queue with a mutex and a condition variable
   does the same.
3. **Structured exceptions.** The servers survive a bad packet handler because `catch (...)`
   also takes access violations (`/EHa`, `_set_se_translator` in `BSDebug.cpp`, `__try` in
   `BSLib`, `BSNet`, the framework and the game server). Linux has no equivalent: a signal
   handler may not throw safely. A port needs either `-fnon-call-exceptions` with a
   `SIGSEGV` handler that throws (GCC, works in practice, not guaranteed), or the faults have to
   be fixed and the process restarts on one. This decides how stable a port is, so it comes first.
4. **The compiler.** The code builds with MSVC only: `__declspec`, `C_ASSERT` layouts, MSVC
   container layouts (`BSLib\Toolset.h`, `tools\gen_stl.py`), `#pragma pack`, `__thiscall`
   function pointers, `<windows.h>` types in the packet structures (`DWORD` must stay 4 bytes,
   `long` is 8 on 64-bit Linux). clang with a small `windows.h` replacement is the shortest way.
   The x64 build (`ARCH=x64`) has to come first; 32-bit Linux is not worth a port.
5. **The database.** `BSLib\DB\Database.cpp` and `DBQuery.cpp` use plain ODBC, which unixODBC
   offers with the same functions. The driver is the Microsoft ODBC Driver for SQL Server or
   FreeTDS; the connection strings name the driver (`DRIVER={SQL Server}`) and have to change.
   `SQLWCHAR` is 2 bytes there and `wchar_t` is 4.

## Per module

| Module | Windows dependency | Replacement |
|---|---|---|
| **BSLib** `thread\SynchObject`, `SimpleThread`, `ThreadManager` | critical sections, semaphores, `CreateThread`, `SuspendThread`, thread priorities, the thread thunk (code made at run time) | `pthread` mutexes (recursive), `sem_t`, `pthread_create` with a context pointer instead of the thunk; the suspended start becomes a wait on a condition |
| BSLib `file\FileLegacy`, `FileMM`, `FileSystem`, `Util\StringCheck` | `CreateFileA`, `CreateFileMappingA`, `MapViewOfFile` | `open`, `mmap`; paths need `/` and the right case |
| BSLib `Util\DateTimeUtil`, `TimeSpan` | `GetLocalTime`, `FILETIME`, `GetDateFormatA` | `clock_gettime`, `localtime_r`, `strftime` |
| BSLib `Util\StringUtil`, `lstrcmpiA`, `IsDBCSLeadByte` in many files | the ANSI code page of the system | `iconv` with a code page from `Server.cfg`; `strcasecmp` |
| BSLib `Util\Registry` | registry | no server needs it; leave it out |
| BSLib `BSDebug`, `CrashReport`; framework `CrashDump` | `dbghelp.dll` (minidumps, stack walk), `SetUnhandledExceptionFilter`, `wininet.dll` for the upload | core dumps or Breakpad, `backtrace()`, libcurl |
| **BSNet** | see above; `GetAdaptersInfo`, `CoCreateGuid` (random numbers for the key exchange), `mswsock.dll`, `GlobalMemoryStatus` | `getifaddrs`, `getrandom`, nothing, `sysconf` |
| BSNet `UdpPing` | a receive thread that is suspended and resumed | a flag |
| **ServerFramework** `ServerApp`, `ServerProcess` | named semaphore (one instance), `GetIpAddrTable`, timer queue | lock file, `getifaddrs`, a timer thread or `timerfd` |
| ServerFramework `ServerConsole` | console functions, named event, `RegisterWaitForSingleObject` | standard input and output, `SIGINT` and `SIGTERM` |
| ServerFramework `ServerConfig` | `CreateFileA`, module path | `open`, `/proc/self/exe` |
| ServerFramework `SimpleFTP` | WinINet FTP (crests) | libcurl |
| **GatewayServer** `CertifyDB` | WinINet and `UrlEscapeA` (web login) | libcurl |
| GatewayServer `IBUVProcess` | `ImageTrans.dll` (image code at the login), closed 32-bit DLL | its own drawing code, or the server without image code, as now when the DLL is missing |
| **AgentServer** `XTrap` | `XTrap4Server.dll`, closed 32-bit DLL | none; the server runs without it |
| **GlobalManager** `Billing\BaseBillingMgr` | billing DLLs, closed | the built-in dummy billing |
| GlobalManager `GlobalManagerMainProcess` | `GetPrivateProfileStringA` (ini file) | a small ini reader |
| GlobalManager `IOCP`, `ThreadEx` | a second completion port, `TerminateThread` | the queue above, a stop flag |
| **MachineManager** | `CreateProcessA`, process list, `TerminateProcess` | `fork` / `exec`, `SIGTERM`, then `SIGKILL` |
| MachineManager `PerfCounter` | PDH performance counters (CPU, memory, network) | `/proc/stat`, `/proc/meminfo`, `/proc/net/dev` |
| **DownloadServer**, **FarmManager** | nothing beyond BSLib, BSNet and the framework | |
| **SR_ShardManager** `MainProcessServer`, **SR_GameServer** `Game` | `SetLocalTime`: the farm sets the clock of the machine | leave it to NTP |
| SR_ShardManager and ServerCommon `CgiCallForMuiltiFarmMgr` | WinINet | libcurl |
| SR_GameServer `GameServer` | `CreateThread`, `userdump.exe` of the endless loop check | `pthread`, `gcore` |
| SR_GameServer `AINavDataManager`, `Quest\NormalEvent`, `Quest\QuestBase`, NavMesh_new `MapLoader` | `FindFirstFileA` with patterns, the current directory | `opendir` with `fnmatch`, paths below a data folder |
| GFXFileManager.dll and `AutoFileManager` | a DLL with COM like interfaces, shared memory between processes (`FMInfo.cpp`) | linked in statically; only the plain file manager is needed by the servers |
| Lua 5.1.4 | `loadlib.c` for DLLs | the POSIX part of the same file |

`DebugBreak` after a failed assertion (NavMesh_new, EngineCommon, ServerCommon) becomes
`raise(SIGTRAP)`.

## A sensible order

1. Fix what the x64 build needs (done in this branch, see [MODERNIZE.md](MODERNIZE.md)).
2. Compile BSLib with clang on Linux, with the tests in `tests\`.
3. BSNet on `io_uring` or `epoll`; check it against `tests\world_client.py` with DownloadServer
   and FarmManager, which need no database.
4. GlobalManager and GatewayServer (ODBC), then MachineManager, AgentServer, SR_ShardManager and
   last SR_GameServer.

Linux and Windows servers can work in one farm meanwhile: the packets between them do not change
between builds, which `tests\PacketSizes.cpp` checks.
