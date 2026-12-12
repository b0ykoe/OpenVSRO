@echo off
rem Builds targets of targets.py (the build description) with Ninja and one of the toolchains of
rem toolchain\env.cmd: Visual Studio 2026 (MSVC v145) by default, or the VC++ 2005 SP1 of the
rem original binaries.
rem
rem   build.cmd                       the libraries ("all")
rem   build.cmd gameserver            SR_GameServer.exe
rem   build.cmd servers               every server exe
rem   build.cmd client                sro_client.exe (needs DXSDK_LIB, docs\INSTALL.md)
rem   build.cmd FAST=1 client         the same without /GL /LTCG, below build\fast
rem   build.cmd TOOLSET=vc80 servers  with VC++ 2005 SP1, below build\vc80
rem   build.cmd ARCH=x64 servers gameserver gfxfilemanager      64-bit servers, below build\x64
rem   build.cmd NO_UI=1 servers gameserver    servers without any window code, below build\noui
rem   build.cmd tests                 the tests (tests\*.cpp), run with it
rem   build.cmd clean                 deletes the output folder of the configuration
rem
rem Options are NAME=VALUE arguments (targets.py OPTIONS). tools\gen_ninja.py writes
rem <output folder>\build.ninja from targets.py when it is missing or the options changed, and
rem runs toolchain\ninja\ninja.exe on it; the build file writes itself again when targets.py
rem changes.
rem
rem Needs the toolchain, toolchain\ninja (tools\setup.ps1 fetches it), Python on PATH and, for the
rem client, DXSDK_LIB - toolchain\local.cmd sets that, and tools\setup.ps1 writes it.
rem
rem setlocal restores the current directory and the environment as well, so no pushd/popd is
rem needed: cmd keeps reading this file from the directory it was started in.
setlocal
cd /d "%~dp0"
rem The toolchain is chosen before Python runs: TOOLSET= and ARCH= are read here too. cmd splits
rem arguments at "=", so the value is the next argument (gen_ninja.py parses all of them from %*).
set "ALL_ARGS=%*"
:args
if "%~1"=="" goto toolchain
if /i "%~1"=="TOOLSET" set "TOOLSET=%~2"
if /i "%~1"=="ARCH" set "ARCH=%~2"
shift
goto args
:toolchain
call "%~dp0toolchain\env.cmd" "%TOOLSET%" "%ARCH%" || (
    echo [build.cmd] The toolchain is not ready ^(docs\INSTALL.md^).
    exit /b 1
)
rem vcvarsall.bat may change the directory (VSCMD_START_DIR).
cd /d "%~dp0"
where python >nul 2>nul || (
    echo [build.cmd] Python is not on PATH as "python" ^(docs\INSTALL.md^).
    exit /b 1
)
python -I tools\gen_ninja.py --build %ALL_ARGS%
exit /b %ERRORLEVEL%
