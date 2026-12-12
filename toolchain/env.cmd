@echo off
rem Puts the Visual Studio 2026 (version 18) C++ x86 toolchain on PATH/INCLUDE/LIB for this shell:
rem cl, link, lib, rc and mt of the newest MSVC 14.5x (v145) toolset and the Windows SDK, through
rem the official vcvarsall.bat. Any edition works (Build Tools, Community, Professional,
rem Enterprise) with the "MSVC v145 - VS 2026 C++ x64/x86 build tools" component; the launcher
rem also needs "C++ MFC for latest v145 build tools (x86 & x64)" (docs\INSTALL.md).
rem
rem The build targets x86 (Win32). On a 64-bit Windows the 64-bit hosted compiler is used
rem (amd64_x86 / arm64_x86): the /LTCG links of the big exes need more than 4 GB.
rem
rem OPENVSRO_VS=<install folder> picks an installation instead of the newest VS 2026 one.
rem Calling this file again in the same shell only reloads toolchain\local.cmd.
if /i "%VSCMD_ARG_TGT_ARCH%"=="x86" if "%VisualStudioVersion%"=="18.0" goto local

set "OPENVSRO_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if defined OPENVSRO_VS goto have_vs
if not exist "%OPENVSRO_VSWHERE%" (
    echo [env.cmd] vswhere.exe is missing: Visual Studio 2026 is not installed ^(docs\INSTALL.md^).
    exit /b 1
)
for /f "usebackq delims=" %%i in (`"%OPENVSRO_VSWHERE%" -latest -products * -version [18.0^,19.0^) -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "OPENVSRO_VS=%%i"
if not defined OPENVSRO_VS (
    echo [env.cmd] No Visual Studio 2026 with the MSVC v145 x64/x86 build tools found ^(docs\INSTALL.md^).
    exit /b 1
)
:have_vs
if not exist "%OPENVSRO_VS%\VC\Auxiliary\Build\vcvarsall.bat" (
    echo [env.cmd] "%OPENVSRO_VS%" has no VC\Auxiliary\Build\vcvarsall.bat ^(C++ build tools missing^).
    exit /b 1
)
set "OPENVSRO_HOST=x86"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "OPENVSRO_HOST=amd64_x86"
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "OPENVSRO_HOST=amd64_x86"
if /i "%PROCESSOR_ARCHITECTURE%"=="ARM64" set "OPENVSRO_HOST=arm64_x86"
rem vcvarsall.bat runs vswhere.exe itself and expects it on PATH.
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
call "%OPENVSRO_VS%\VC\Auxiliary\Build\vcvarsall.bat" %OPENVSRO_HOST% >nul
where cl >nul 2>nul || (
    echo [env.cmd] vcvarsall.bat %OPENVSRO_HOST% of "%OPENVSRO_VS%" did not put cl.exe on PATH.
    exit /b 1
)

:local
rem Machine specific paths written by tools\setup.ps1 (DXSDK_LIB for the client link,
rem optional CLIENT_RES / LAUNCHER_RES for the original resources).
if exist "%~dp0local.cmd" call "%~dp0local.cmd"
exit /b 0
