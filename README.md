# VSRO_Rewrite

C++ rewrite of the Joymax Silkroad Online (vSRO) server modules, based on the IDA analysis in
`..\VSRO_Analysis` (function names, behaviour comments, per-module progress markdown).

Built with **Visual Studio 2026** (MSVC v145, `cl 19.5x`, x86, static CRT) by default. The
original binaries were built with Visual C++ 2005 SP1, which stays selectable
(`build.cmd TOOLSET=vc80`); the code generation options stay the originals' with both. What differs
between the two, and how it was checked, is in [docs/MODERNIZE.md](docs/MODERNIZE.md).

## Layout

| Path | Content |
|---|---|
| `toolchain/` | Environment script for the compilers, the fetch scripts (Ninja, the portable VC++ 2005 SP1) and a smoke test |
| `JMX_Library/` | Shared libraries, laid out like the original `D:\WORK2005\JMX_Library` tree (BSLib, BSNet) |
| `JMX_ServerFramework/` | Server framework, laid out like `D:\WORK2005\JMX_ServerFramework` (server application base, processes, overlap jobs, server data, config, monitor GUI, NT service) |
| `JMX_CommonServers/` | Server applications: GatewayServer, DownloadServer, MachineManager, FarmManager (`build.cmd gateway download machine farm`). FarmManager is built on the older 2007 framework, see [its README](JMX_CommonServers/FarmManager/README.md) |
| `docs/address-map.tsv` | Original function address and IDA name for every ported function |
| `docs/original-bugs/` | Bugs found in the originals; reproduced on purpose and marked `BUG(<ID>)` in the code |
| `toolchain/test/` | Smoke test: `hello.cpp` reports the compiler (`_MSC_VER` 1950 or later, 1400 with VC++ 2005) |

## Build

A step by step setup -- Visual Studio 2026, the DirectX SDK, the server keys in `Server.cfg`,
and the command line, Visual Studio, Rider and CLion builds -- is in
[docs/INSTALL.md](docs/INSTALL.md).

```bat
build.cmd
build.cmd servers
build.cmd FAST=1 gameserver
```

`build.cmd` builds the libraries (the base build and the per-module builds), `build.cmd servers`
the server exes (`gateway download machine farm agent global shard`), `build.cmd gameserver`
SR_GameServer.exe. [`targets.py`](targets.py) is the build description: every target, flag set,
define set and source list (in link order), with the reasons behind them. `tools\gen_ninja.py`
turns it into `build\build.ninja` (`FAST=1`: `build\fast\build.ninja`) and `build.cmd` runs it
with [Ninja](https://ninja-build.org/) (`toolchain\ninja`, fetched by `tools\setup.ps1`): one
compile per object with `/showIncludes`, so a changed header or a changed define / flag rebuilds
exactly what it affects, the targets compile in parallel and a build with nothing to do takes a
fraction of a second. `tools\gen_ninja.py` also writes `compile_commands.json` next to the build
file for clangd / editors.

Compiler and linker options follow the original binaries (PE headers, Rich headers, code
patterns): `/O2 /GL /EHa /GS /MT`, link `/LTCG /DEBUG /INCREMENTAL:NO /RELEASE`, `/OPT:NOREF
/OPT:NOICF` for the 2007-project servers and `/OPT:REF /OPT:ICF` for SR_ShardManager and
SR_GameServer (plus `/LARGEADDRESSAWARE`), system libraries in the original import order and the
manifest embedded with `mt.exe` (without UAC settings, like the originals'). See the comments in
`targets.py`.

The class layouts of the originals are recorded next to the classes as `C_ASSERT`s. The few sizes
and offsets that depend on the compiler's C++ library or MFC name both values:
`BS_LAYOUT(<VC++ 2005>, <Visual Studio 2026>)`. The build uses the checked-iterator mode of the
originals (`_ITERATOR_DEBUG_LEVEL=1`, VC++ 2005's `_SECURE_SCL=1`), which also gives the originals'
`std::string` and container sizes; a failed check throws `std::out_of_range` as in the originals
(`JMX_Library/BSLib/Toolset.h`, `tools/gen_stl.py`).

The original source paths survive in assert strings (`D:\WORK2005\JMX_Library\BSLib\...`,
`D:\WORK2005\JMX_ServerFramework\ServerFramework\...`, `D:\WORK2005\JMX_CommonServers\<Server>\...`);
the repo follows that layout. Where a file name is not recorded (the network library is only known
from the `IBSNet` interface), the name is a guess.

## Toolchain

```bat
toolchain\env.cmd                                    :: per shell: PATH/INCLUDE/LIB of VS 2026 (x86)
cl /nologo /O2 /MT /EHsc toolchain\test\hello.cpp
toolchain\env.cmd vc80                               :: VC++ 2005 SP1 instead (toolchain\fetch_msvc8.ps1)
```

`toolchain\env.cmd` finds the newest Visual Studio 2026 install with the C++ build tools through
`vswhere` and runs its `vcvarsall.bat` for x86 (64-bit hosted on a 64-bit Windows);
`OPENVSRO_VS=<install folder>` picks a specific install. The launcher additionally needs the MFC
component. Setup details: [docs/INSTALL.md](docs/INSTALL.md).

## Disclaimer

This project is for educational and research purposes: studying how a mid-2000s MMO server was
built and keeping it interoperable for private study. It is not affiliated with or endorsed by
Joymax or any publisher of Silkroad Online. "Silkroad Online" and related names are trademarks of
their respective owners.

The repository contains only original code written for this project. No original binaries, game
data, client files or database content are included, and none will be accepted. To run anything
built from here you need your own legitimately obtained copy of the game files.
