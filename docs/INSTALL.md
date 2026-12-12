# Install and build

The compiler is Visual Studio 2026 (MSVC v145, x86). Everything else the build needs lives
inside the repository folder: Ninja is fetched into `toolchain\ninja`, the DirectX SDK is reached
through a junction, and the machine specific paths sit in one generated file. No original game
data is ever copied in.

- [1. What you need](#1-what-you-need)
- [2. Clone](#2-clone)
- [3. The DirectX SDK](#3-the-directx-sdk-client-only)
- [4. Run the setup script](#4-run-the-setup-script)
- [5. Build from the command line](#5-build-from-the-command-line)
- [6. Build in an IDE](#6-build-in-an-ide)
- [7. Keys from your own binaries](#7-keys-from-your-own-binaries)
- [8. Troubleshooting](#8-troubleshooting)

---

## 1. What you need

| | Why | Where |
|---|---|---|
| **Windows 10/11, x64** | the build is x86, the tools are Windows only | — |
| **Git** | clone the repository | <https://git-scm.com/download/win> |
| **Python 3.8+ on `PATH` as `python`** | `build.cmd` runs `tools\gen_ninja.py` and the resource copier, and the key generators are Python | <https://www.python.org/downloads/windows/> — tick *Add python.exe to PATH* |
| **Visual Studio 2026** (any edition, or the *Build Tools for Visual Studio 2026*) | the compiler: MSVC v145 (`cl 19.5x`), x86 | <https://visualstudio.microsoft.com/downloads/> — see [below](#visual-studio-2026) |
| **DirectX SDK (August 2009)** | only to link `sro_client.exe` | see [step 3](#3-the-directx-sdk-client-only) |
| **Your own original binaries** | they carry the resources and the server keys that are not in this repository | your own legitimately obtained copy of the game |

The original binaries were built with Visual C++ 2005 SP1; this repository builds them with the
current compiler by default, in the originals' checked-iterator mode (`_ITERATOR_DEBUG_LEVEL=1`).
The old compiler stays available as the reference: `tools\setup.ps1 -Vc80` (or
`toolchain\fetch_msvc8.ps1`) downloads the portable VC++ 2005 SP1 into `toolchain\msvc8sp1`, and
`build.cmd TOOLSET=vc80 <target>` builds with it, below `build\vc80`. It needs no Visual Studio
installation. Both outputs can sit next to each other; [MODERNIZE.md](MODERNIZE.md) has the
differences.

### Visual Studio 2026

Install either Visual Studio 2026 (Community, Professional or Enterprise) or the smaller *Build
Tools for Visual Studio 2026* with:

| Component (Visual Studio Installer) | Needed for |
|---|---|
| **Desktop development with C++** workload (it brings *MSVC v145 - VS 2026 C++ x64/x86 build tools* and a Windows 11 SDK) | everything |
| **C++ MFC for latest v145 build tools (x86 & x64)** (*Individual components*) | `build.cmd launcher` (the launcher is an MFC application) |

An existing install gets the MFC component through *Visual Studio Installer > Modify >
Individual components*. `toolchain\env.cmd` finds the newest Visual Studio 2026 with `vswhere`
and loads its x86 compiler through `vcvarsall.bat` (on a 64-bit Windows the 64-bit hosted
compiler, which the `/LTCG` links need); `OPENVSRO_VS=<install folder>` picks another install.
Visual Studio updates keep the compiler current; nothing is pinned in the repository.

The IDE itself is optional: `build.cmd` only needs the build tools. The IDEs are covered in
[step 6](#6-build-in-an-ide).

### The original binaries

No original code, binary, game data or database content is in this repository, and none will be
accepted. Two files from your own copy are read at build time (never copied in, never
committed):

| File | Supplies |
|---|---|
| `silkroad.exe` (the launcher) | the launcher's dialogs, bitmaps and icons |
| `sro_client.exe` | the client's icons, cursors, dialogs, string tables and version info |

Everything still builds without them; the affected exe just gets no resources. No key is compiled
in: the servers read theirs from `Server.cfg` at run time
([step 7](#7-keys-from-your-own-binaries)), so the same exes work with any setup.

---

## 2. Clone

```bat
git clone https://github.com/OpenVSRO/OpenVSRO
cd OpenVSRO
```

Keep the path short if you can: some of the source paths are long.

---

## 3. The DirectX SDK (client only)

Needed only for `build.cmd client`: the client links `d3d9.lib`, `d3dx9.lib`, `dsound.lib`,
`ddraw.lib` and `dxguid.lib`. The **headers** are already in `ThirdParty\DirectX`, so only the
libraries come from the SDK. Server builds do not need it at all.

Use the **August 2009** SDK — the same vintage as the original client:

1. Download `DXSDK_Aug09.exe`: <https://archive.org/details/dxsdk_aug09>
2. Run it and accept the licence.
3. On the **Installation Options** page, open the dropdown next to **DirectX Symbol Files** and
   pick *This feature will be installed on local hard drive*. The other features can stay as they
   are.

   ```
   Install DirectX Runtime
   DirectX Documentation
   DirectX Samples and Source Code
   DirectX Utilities
   DirectX Headers and Libs          <- needed
   DirectX Redistributable Files
   DirectX Symbol Files              <- switch this on
   ```
4. Finish the install. The default location is
   `C:\Program Files (x86)\Microsoft DirectX SDK (August 2009)`.

The setup script finds it there by itself. If you installed it somewhere else, pass the folder:
`-DxSdk "E:\SDKs\Microsoft DirectX SDK (August 2009)"`.

> The June 2010 SDK also works for the libraries, but its installer fails with error **S1023** on
> machines that have a newer Visual C++ 2010 redistributable. August 2009 avoids that.

---

## 4. Run the setup script

```powershell
powershell -ExecutionPolicy Bypass -File tools\setup.ps1
```

With your own binaries — one or more folders, searched for all four files:

```powershell
powershell -ExecutionPolicy Bypass -File tools\setup.ps1 -Originals "D:\vSRO\server,D:\vSRO\client\bin"
```

What it does:

| Step | Result |
|---|---|
| checks the compiler | Visual Studio 2026 with the C++ x86 build tools, and the MFC component the launcher needs |
| fetches Ninja | `toolchain\ninja` (pinned by SHA-256) |
| finds the DirectX SDK | `toolchain\dxsdk` — a directory junction, so no absolute SDK path ends up in the build |
| finds your originals (`-Originals`) | the `sro_client.exe` / `silkroad.exe` whose resources the client and launcher builds copy |
| writes `toolchain\local.cmd` | `DXSDK_LIB`, and `CLIENT_RES` / `LAUNCHER_RES` when the matching exe was found |
| checks | prints the `cl` banner of `toolchain\env.cmd`; it must say `Version 19.5x... for x86` |

`toolchain\env.cmd` calls `toolchain\local.cmd`, so the command line build and the IDE projects
both see those variables. Both generated files are in `.gitignore`.

Options:

| Option | Meaning |
|---|---|
| `-DxSdk <folder>` | use this DirectX SDK instead of searching |
| `-Originals <folder>[,<folder>...]` | folders holding your own original binaries |
| `-SkipToolchain` | do not download Ninja |

---

## 5. Build from the command line

```bat
build.cmd                     the libraries
build.cmd servers             every server exe
build.cmd gameserver          SR_GameServer.exe
build.cmd gfxfilemanager      GFXFileManager.dll
build.cmd launcher            Silkroad.exe
build.cmd client              sro_client.exe
build.cmd smc_all             SMC: smc.exe, CommonGuiControl.dll, SMPlugins\*.dll
build.cmd clean               delete build\
build.cmd clean gameserver    a clean SR_GameServer.exe
build.cmd FAST=1 client       without /GL and /LTCG, into build\fast\bin
```

`build.cmd` puts the Visual Studio 2026 toolchain on `PATH` for that one call
(`toolchain\env.cmd`) and builds the targets with
Ninja (`toolchain\ninja\ninja.exe`, fetched by `tools\setup.ps1` or `toolchain\fetch_ninja.ps1`).
The build description is `targets.py` in the repository root: per target its compile flags and
defines, its source files in link order, libraries, resources and link options, with the
reasons. `tools\gen_ninja.py` turns it into `build\build.ninja` (`FAST=1`:
`build\fast\build.ninja`) and `build\compile_commands.json`: one compile per object with
`/showIncludes`, so Ninja knows every header each object includes. A changed header, define or
flag rebuilds exactly the objects it affects; the build file writes itself again when
`targets.py` changes, and `build.cmd` writes it again when its options (`FAST=1`,
`DXSDK_LIB=...`, `CLIENT_UI_LANGUAGE=...`, ...) or the ones of `toolchain\local.cmd` change.
Everything lands in `build\bin`.

`build.cmd` is the only entry point; `toolchain\env.cmd` alone puts the toolchain on `PATH` of
the current shell (for running `cl` by hand).

### Adding a source file or a target

Put the `.cpp` into the source list of its target in `targets.py` (`CLIENT` for the client,
`GS` for SR_GameServer, ...), at the place its code has in the original (link order), or at the
end when that is unknown. A source folder the target has not compiled from yet also needs an
entry in that target's `b.compiler(...)` folder map (the compilers without a map mirror every
folder). A new target: a compiler, a source list, `b.link` / `b.lib` and `b.alias` - see the
header of `targets.py`. Then run `build.cmd <target>`; `tools\gen_ide_projects.py` again for the
IDE file lists.

| Target | Builds |
|---|---|
| `all` (default) | the static libraries, base build and per-module builds |
| `servers` | `gateway download machine farm agent global shard` |
| `gameserver` | `SR_GameServer.exe` |
| `client_lib` | the ported client files into `build\lib\sro_client.lib` |
| `client` | `sro_client.exe` |
| `launcher` | `Silkroad.exe` |
| `gfxfilemanager` | `GFXFileManager.dll` |
| `clean` | removes `build\` |

> `build.cmd` rebuilds the objects a changed define, flag or header affects by itself; no object
> folder has to be deleted after changing an option.

---

## 6. Build in an IDE

`OpenVSRO.sln` is laid out like the original `SRO_Server.sln`: numbered solution folders with one
project per library, framework, server and client part. The numbers exist only in the solution;
the folders on disk keep the original source tree.

| Solution folder | Projects (build target) |
|---|---|
| `10-Library` | `BSLib`, `BSNet`, `EngineCommon`, `GFXFileManager` (`gfxfilemanager`), `gfxmainframe`, `NavMesh_new`, `ThirdParty` |
| `20-Framework` | `ClientNet` (`Common\Framework`), `ServerFramework` (`all`, the libraries) |
| `30-Common Servers` | `AgentServer` (`agent`), `DownloadServer` (`download`), `FarmManager` (`farm`), `GatewayServer` (`gateway`), `GlobalManager` (`global`), `MachineManager` (`machine`) |
| `40-ContentsServers` | `SR_GameServer` (`gameserver`), `SR_Quest` (`SR_GameServer\Quest`), `SR_ShardManager` (`shard`), `ServerCommon` |
| `50-Tools` | `CertificationServer` (cargo) |
| `60-Client` | `Client` (`client`), `Landscape`, `Launcher` (`launcher`) |

The projects without a target are for navigation only: their code is compiled into the exes that
use it, so they are not part of the solution build. The built projects depend on each other in
a chain, so the IDE never runs two builds at once (the build compiles in parallel itself).
`tools\gen_ide_projects.py` writes the solution and the projects; run it again after adding or
removing files.

They are MSBuild **Makefile projects** for the v145 toolset: the IDE never compiles anything
itself, it runs `build.cmd`, which uses the same Visual Studio 2026 compiler. IntelliSense uses
the toolset's own headers plus the include paths and defines in `ide\OpenVSRO.props` and the
projects.

### The two configurations

Both of them are the same build, with the `FAST` option of `targets.py` as the difference:

| Configuration | Runs | Code generation | Output |
|---|---|---|---|
| `Release` | `build.cmd <target>` | `/O2 /GL` + `/LTCG` | `build\bin` |
| `Debug` | `build.cmd FAST=1 <target>` | `/O2`, no `/GL`, no `/LTCG` | `build\fast\bin` |

`Release` is the build to ship, with the originals' code generation options. Its
single-threaded LTCG link is the slow part, above all for `SR_GameServer.exe`. `Debug` moves the
code generation into the parallel compile instead, which makes the link short; use it while
working. Neither is a `/MD` + `_DEBUG` build (there is no debug CRT here, the originals are `/MT`
release builds), and **both** are `/Z7 /DEBUG` builds with a PDB next to the exe, so you can set
breakpoints and get a real call stack in either one.

The two trees are separate, so switching configuration does not invalidate the other build.

### Regenerating the project files

`ide\*.vcxproj` lists every source file, and `ide\*.vcxproj.filters` puts it in a folder that
mirrors the source tree. A directory that holds no files of its own is not a folder — its
subdirectories are (`JMX_CommonServers` → `AgentServer`, `DownloadServer`, ...). Both files are
generated:

```
py tools\gen_ide_projects.py
```

Run it after adding or removing source files, or just let Visual Studio add the file — with real
file lists (instead of the `**\*.cpp` wildcards this used to have) it can do that itself, and it
no longer warns about "Wildcards and/or some other MSBuild constructs" on every load. Adding a
file to a project is only for navigation; what actually gets compiled is the source list in
`targets.py`.

### Visual Studio 2026

1. Install the components of [step 1](#visual-studio-2026). The projects use the v145 toolset
   and open without retargeting.
2. `File > Open > Project/Solution` → `OpenVSRO.sln`.
3. Pick `Debug | Win32` or `Release | Win32` in the toolbar (see the table above), then
   `Build > Build Solution`, or right-click a single project → `Build`.
4. Solution Explorer shows each project as its source folders (`GatewayServer`, `ServerCommon`,
   `SR_GameServer`, `client` ...) — the same tree Rider shows. `Ctrl+,` searches all of them.
5. To debug a server, right-click it → `Set as Startup Project` and press `F5`. The debugger
   command of every exe project is already set to that configuration's output, so there is
   nothing to configure. The PDBs next to the exes are real: breakpoints and call stacks work.

### JetBrains Rider

1. Rider needs the Visual Studio 2026 toolchain for the C++ project model — the Build Tools for
   Visual Studio 2026 are enough, no full VS install.
2. `File > Open` → `OpenVSRO.sln`. Rider loads the same MSBuild Makefile projects, with the same folders
   and the same two configurations.
3. Pick `Debug | Win32` or `Release | Win32` in the configuration dropdown and press
   `Build Solution`.
4. The projects that produce an exe come with their debugger command set, so Rider's generated
   run configuration starts the right binary. `Run > Edit Configurations` → an *Executable*
   configuration if you want different arguments or a different working directory.

### JetBrains CLion

CLion does not read `.sln`. Open the repository folder and add a **custom build target**
(`Settings > Build, Execution, Deployment > Custom Build Targets`) with a toolchain whose build
tool is `build.cmd` and the target name as its argument, and a *Visual Studio* toolchain (Visual
Studio 2026, architecture `x86`) for code insight. `build\compile_commands.json` (written by
`build.cmd`) can serve as the compilation database instead.

### Visual Studio Code

Add a task that runs `build.cmd`:

```json
{
  "version": "2.0.0",
  "tasks": [
    { "label": "gameserver", "type": "shell", "command": "build.cmd gameserver", "group": "build" }
  ]
}
```

---

## 7. Keys from your own binaries

The originals have two keys compiled in that must match the other side of the setup. The
rewrite does not compile them in: it reads them at run time from the module's block of
`Server.cfg` (the file every server module reads, next to the exe). Without the line the key is
empty.

| `Server.cfg` block / line | Must match | Without it |
|---|---|---|
| `SR_GameServer` / `SilkDataHashKey` | the billing side (`SilkHashKey` of `tools\CertificationServer`'s `Certification.xml`) | every silk answer is refused: *Failed to getting silk data: received md5 string is invalid* |
| `GatewayServer` / `CertifyUserKey` | the `_CertifyUser` procedure of the account database | `_CertifyUser` gets an empty publisher key and refuses the logins |

```
SR_GameServer
{
	Certification "192.168.1.121",15882
	SilkDataHashKey                 "<key>"
}
```

Two generators read the key out of your own copy of the original exe and write the line into
`Server.cfg` (the one next to the exe, or the path given as second argument). They never print
the key:

```bat
py tools\gen_silk_constants.py "D:\vSRO\server\SR_GameServer.exe"
py tools\gen_certify_constants.py "D:\vSRO\server\GatewayServer.exe" "D:\OpenVSRO\server\Server.cfg"
```

The scripts accept any build: they find the value by structure (a string, the instruction that
pushes it, a code signature), not at a fixed address. When the code has a different shape, or
the candidates disagree, the script stops with "... was not found" / "... is ambiguous" and
writes nothing, instead of a wrong key. The original servers ignore the two extra lines, so one
`Server.cfg` serves both.

The launcher's pack file key is built in (`169841`, the same key `sro_client` uses for the same
pack files). `tools\gen_security_constants.py` only regenerates the security tables that are
already built in (`build.cmd SECURITY_CONSTANTS=1 ...`, for another client version).

### Public address

Every server module reports the first non-loopback address of its machine as its public
address (a public one when there is one). On a machine with several adapters (VPN, Hyper-V) that
can be the wrong one. A `PublicIP` line in the `Common` block of `Server.cfg` (or in one module's
block) fixes the reported address, like the "IP patch" of the original exes:

```
Common
{
	PublicIP                        "203.0.113.10"
	...
}
```

Only a valid `a.b.c.d` value is taken; without the line the detected address is used, as in the
original. The original servers ignore the line.

### Window or console

Not in the originals. Every server runs with its window (the default) or in a console:

```
Common
{
	ServerUI                        "console"
	...
}
```

`"window"` is the other value; any other one is a configuration error. The line can also stand in
one module's block. A switch on the command line comes first:

```
GatewayServer.exe -console
GatewayServer.exe -window
```

Console mode does not load `ServerFrameworkRes.dll`. The log goes to a console of its own or, when
the output is redirected, into that file or pipe. Nothing waits for a click: message boxes and
failed assertions become log lines. The exit code is 0 after a regular stop, and not 0 when the
start failed.

The commands of the window's menus are typed there:

| Command | What it does |
|---|---|
| `status` | state and counters of the server (the monitor view) |
| `servers` | the servers of the farm and the links of this one |
| `dump [version \| msg \| custom \| all]` | the diagnostic dumps |
| `log save \| clear \| saveclear` | the log since the start, as `ReportLog_[...].txt` |
| `suspected register \| unregister \| show` | suspected users (SR_ShardManager) |
| `reload` | quest scripts (SR_GameServer) |
| `quit` | stops the server, like Ctrl+C. With `PromptAtClose` it has to be typed twice |

Use `quit`, Ctrl+C or MachineManager to stop a server. Windows itself ends a console program a few
seconds after its window is closed, and SR_ShardManager needs up to 45 seconds to save everything
(that is why the close button is switched off there).

MachineManager starts the other servers without a switch, so they follow `Server.cfg`. It asks
them to stop through an event and waits up to 120 seconds (`ShutdownProcessTimeout`, in
milliseconds, changes that); only then it ends the process.

After a restart of SR_ShardManager restart SR_GameServer too. A running game server connects
again, but its monster counters start from zero and it writes more than a thousand dump files when
it stops. The VC++ 2005 build does the same.

`build.cmd NO_UI=1 servers gameserver gfxfilemanager` builds servers without any window code, below
`build\noui`. They always run in console mode.

### 64-bit servers

`build.cmd ARCH=x64 servers gameserver gfxfilemanager` builds the servers and GFXFileManager.dll
as 64-bit programs, below `build\x64`. The packets are the same, so 32-bit and 64-bit servers work
in one farm, with the same databases, data folders and client. The client and the launcher stay
32-bit.

- Put the 64-bit `GFXFileManager.dll` next to 64-bit servers. A DLL of the other kind is refused
  with a line in the log.
- The closed DLLs exist as 32-bit ones only: AgentServer runs without XTrap, GlobalManager without
  a billing DLL, and GatewayServer has no image code. The gateway then needs `IBUVEnabled "0"`
  (below), otherwise it does not start.
- The 64-bit servers use more memory (SR_GameServer about 3.5 GB instead of 2.2 GB after some
  hours of testing with all regions loaded), but have no 2 to 4 GB limit.

[MODERNIZE.md](MODERNIZE.md) lists what was tested.

### Login without the image code

Not in the originals. `IBUVEnabled "0"` in the `GatewayServer` block of `Server.cfg` switches the
image code at the login off: `ImageTrans.dll` is not loaded and the client is let in without the
question. The default is the original behaviour.

### Crash reports

Not in the originals. **Crash reporting is on by default** in the release builds: every program
(the eight servers, `sro_client.exe`, `Silkroad.exe` and `CertificationServer.exe`) sends its
crashes to the OpenVSRO crash intake (the Kestrel server, a Sentry / Breakpad compatible
intake), so that they can be fixed. `GFXFileManager.dll` has no handler of its own: it runs
inside these programs, and their reports cover it (its PDB is uploaded with the others).

Where the URL comes from, for each program (the first that applies):

1. its configuration: `CrashReportURL` in `Server.cfg`, `URL=` in `Setting\CrashReport.ini`,
   `<CrashReportDsn>` in `Certification.xml` (see below); the value `off` (any case) or `0`
   turns reporting off;
2. otherwise the URL compiled into the build: CI builds compile the project's intake in (the
   repository secrets `KESTREL_MINIDUMP_URL` and, for the certification server, `KESTREL_DSN`).
   A local build has none unless you pass `build.cmd CRASH_REPORT_URL=<minidump URL>` (or set
   it in the environment; characters `A-Z a-z 0-9 : / ? = & . - _ %`), so a local build without
   it and without a configured URL sends nothing, as the originals.

**Servers**: in the `Common` block of `Server.cfg` (or in one module's block):

```
Common
{
	CrashReportURL                  "off"
	CrashReportEnvironment          "production"
	...
}
```

`CrashReportURL "off"` turns it off; another value is the minidump URL to use instead
(`https://<host>/api/<project>/minidump/?sentry_key=<public key>`). Without the line the
compiled-in URL is used. `CrashReportEnvironment` is optional (default `production`).

**Client and launcher**: `Setting\CrashReport.ini` next to `sro_client.exe` / `Silkroad.exe`
(one file for both; it does not exist by default, the original exes ignore it):

```
[CrashReport]
URL=off
Environment=production
```

`URL=off` turns it off for both; another value is the URL to use; no file or no `URL` line: the
compiled-in URL. Note for players and server owners: a client dump holds memory of the game
process (character and server name in the file name, what was loaded at the time of the crash).
The release notes say that reporting is on and how to turn it off.

**Certification server**: `<CrashReportDsn>off</CrashReportDsn>` in `Certification.xml` turns it
off; another value is the Sentry DSN to use (`https://<public key>@<host>/<project>`); without the
element the environment variable `OPENVSRO_SENTRY_DSN`, then the DSN compiled in. It reports
panics (message and stack, release `openvsro@vX.Y.Z`) through the Sentry SDK; it writes no dumps.

What the C++ programs send: one HTTP POST (`multipart/form-data`) per dump, the dump in the
field `upload_file_minidump`, plus the fields `release` (`openvsro@vX.Y.Z` for a release build,
`dev` for a local one: the `OPENVSRO_RELEASE=` option of `build.cmd`), `environment`, `module`
(`SR_GameServer`, `GatewayServer`, ..., `sro_client`, `Silkroad`) and `kind` (`crash` or
`assert`); an assert adds `assert_text`, `assert_file`, `assert_line` and `suppressed_count`.

- **Crashes**: the dump the crash handler writes (servers: `<module>_[date time].dmp` next to
  the exe; client: the dump in `Dump\`, which also holds the last debug-output lines and the
  system / graphics card information; both kept as before) is copied into `CrashReports\` next
  to the exe and sent at once; the crashing process waits at most 10 seconds for it. The
  launcher has no crash handler of its own: a minidump of the crash is written into
  `CrashReports\` and sent, then the system's default handling follows.
- **Asserts** (`BSAssertFail`, the assert dialog): a minidump of the asserting thread is written
  into `CrashReports\` and sent - independent of `DEBUG_OPTION_ASSERT_WRITE_MINIDUMP`, whose dumps
  next to the exe stay as they are. The same assert site (file and line, or the calling address)
  is sent at most once per 10 minutes; how often it fired in between is sent with its next report
  as `suppressed_count`. `BSAssertFail` sends in the background; the assert dialog waits at most
  10 seconds (the dialog or the exit of the process follows).
- A dump is deleted from `CrashReports\` after an HTTP 2xx answer. What could not be sent (no
  network, the process died first, an error answer) stays there and is sent at the next start of
  the same module. Only `CrashReports\` is ever touched.

The release builds upload their PDBs to the intake's symbol endpoint, so the stacks are
symbolicated; a local build reports `dev` and has no symbols there.

### Resources

The client's and the launcher's resources (dialogs, bitmaps, icons, cursors, strings) are in the
repository: `SilkroadOnline\Client\client\res\sro_client.res` and
`SilkroadOnline\Client\Launcher\res\Silkroad.res`, copied from the original 1.188 exes by
`tools\copy_pe_resources.py`. To take them from another exe instead (another client version):

```bat
build.cmd client   CLIENT_RES="D:\vSRO\client\bin\sro_client.exe"
build.cmd launcher LAUNCHER_RES="D:\vSRO\client\bin\silkroad.exe"
```

`tools\setup.ps1 -Originals ...` puts both into `toolchain\local.cmd`, so plain `build.cmd client`
picks them up; without them the repository's copies are used.

---

### The service manager console (SMC)

`build.cmd smc_all` builds the console the way the original ships: `buildin\smc.exe`,
`buildin\CommonGuiControl.dll` and the 16 plugins in `buildin\SMPlugins\` (single
targets: `smc`, `smc_commongui`, `smc_servercontrol`, `smc_security`, `smc_useredit`, ...; see
the SMC block of `targets.py`). To run it, put next to `smc.exe`:

- `SMPlugins\` with the plugin DLLs (the console offers a plugin only to an account whose
  security group has the description `SMC_Plugin_<name>`),
- `ServiceManager.cfg` with the address of the GlobalManager (the "division manager"):

  ```
  SMC
  {
  	DivisionManager "192.168.1.121",15880
  }

  ModulePatch
  {
  	SrcPath ".\Patch_Internal"
  	DestPath ".\Patch_Internal_Comp"
  }
  ```

- for the plugins that read them: `SR_GameRefData\` (SR_UserData, SR_UserEdit, SR_UserLog,
  SR_Statistics), `SMC_ServerControl.cfg`, `SMC_Punishment.cfg` and `MailSender.dll`
  (SR_UserPunishment), `verdata.dll` / `gfxfilemanager.dll` (ModulePatch) - from your own SMC
  folder.

Start it with `smc.exe 1` (like the original it refuses to start without the argument `1`,
which `SMCUpdater.exe` passes). The certification server and the GlobalManager must be running:
the console logs in with an SMC account of the GlobalManager and closes when the connection
drops. The rebuilt console also loads the original plugins and the other way round (same plugin
interface).

## 8. Troubleshooting

| Message | Cause |
|---|---|
| `'cl' is not recognized` | `toolchain\env.cmd` was not called in that shell — use `build.cmd`, or call `toolchain\env.cmd` first |
| `No Visual Studio 2026 with the MSVC v145 x64/x86 build tools found` | install Visual Studio 2026 or its Build Tools with the *Desktop development with C++* workload ([step 1](#visual-studio-2026)) |
| `Cannot open include file: 'afxwin.h'` (launcher) | the *C++ MFC for latest v145 build tools (x86 & x64)* component is not installed |
| `fatal error C1900` / `LNK1257` / `LNK1000` after a Visual Studio update | objects of the previous compiler version with `/GL`: `build.cmd clean <target>` |
| `build.cmd client needs DXSDK_LIB=<DirectX 9 SDK Lib folder>` | the setup script found no SDK: install the August 2009 SDK or pass `-DxSdk` |
| `the silk data key ... was not found` (or another generator's "not found") | the file is not the module the script reads (e.g. GatewayServer.exe given to the silk script), or a build whose code has a different shape |
| `LNK1104: cannot open file 'd3d9.lib'` | `DXSDK_LIB` points at a folder without the x86 libraries — it must be the SDK's `Lib\x86` |
| *Failed to getting silk data: received md5 string is invalid* | `SilkDataHashKey` is missing from the `SR_GameServer` block of `Server.cfg`, or it differs from the billing side's key |
| `python is not recognized` | Python is not on `PATH` under the name `python` (`build.cmd` runs `tools\gen_ninja.py` with it) |
| the Ninja download fails a SHA-256 check | the pinned archive changed upstream — do not bypass the check, open an issue |

---

## What you get

```
build\bin\
    GatewayServer.exe  DownloadServer.exe  MachineManager.exe  FarmManager.exe
    AgentServer.exe    GlobalManager.exe   SR_ShardManager.exe SR_GameServer.exe
    GFXFileManager.dll Silkroad.exe        sro_client.exe
    smc.exe            CommonGuiControl.dll SMPlugins\*.dll
```

Running any of them needs your own legitimately obtained game files, database and configuration.
This repository ships none of that.
