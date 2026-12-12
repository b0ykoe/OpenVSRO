@echo off
rem Builds targets of targets.py (the build description) with Ninja and the Visual Studio 2026
rem C++ toolchain (MSVC v145, x86).
rem
rem   build.cmd                 the libraries ("all")
rem   build.cmd gameserver      SR_GameServer.exe
rem   build.cmd servers         every server exe
rem   build.cmd FAST=1 client   sro_client.exe without /GL and /LTCG, into build\fast
rem   build.cmd clean client    a clean sro_client.exe
rem
rem NAME=VALUE arguments are options of targets.py (FAST, OUT, DXSDK_LIB, CLIENT_RES,
rem LAUNCHER_RES, CLIENT_UI_LANGUAGE, SECURITY_CONSTANTS, DB_FETCH_SINGLE_ROW, OPENVSRO_RELEASE,
rem CRASH_REPORT_URL, AGENT_XTRAP_DETECTION_OFF), the others are targets. tools\gen_ninja.py writes
rem build\build.ninja (FAST=1: build\fast\build.ninja) from targets.py when it is missing or the
rem options changed, and runs toolchain\ninja\ninja.exe on it; the build file writes itself again
rem when targets.py changes. "clean" deletes the configuration's output folder.
rem
rem Needs Visual Studio 2026 with the C++ build tools (toolchain\env.cmd finds it), toolchain\ninja
rem (tools\setup.ps1 fetches it), Python on PATH and, for the client, DXSDK_LIB -
rem toolchain\local.cmd sets that, and tools\setup.ps1 writes it.
rem
rem setlocal restores the current directory and the environment as well, so no pushd/popd is
rem needed: cmd keeps reading this file from the directory it was started in.
setlocal
cd /d "%~dp0"
call "toolchain\env.cmd" || (
    echo [build.cmd] Visual Studio 2026 C++ build tools not found ^(docs\INSTALL.md^).
    exit /b 1
)
rem vcvarsall.bat may change the directory (VSCMD_START_DIR).
cd /d "%~dp0"
where python >nul 2>nul || (
    echo [build.cmd] Python is not on PATH as "python" ^(docs\INSTALL.md^).
    exit /b 1
)
rem cmd splits arguments at "=", so gen_ninja.py parses them from %*.
python -I tools\gen_ninja.py --build %*
exit /b %ERRORLEVEL%
