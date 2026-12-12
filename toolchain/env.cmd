@echo off
rem Puts a C++ toolchain of the build on PATH/INCLUDE/LIB for this shell:
rem
rem   env.cmd                  Visual Studio 2026 (MSVC v145), x86 - the default
rem   env.cmd v145 x64         Visual Studio 2026 (MSVC v145), x64 (the servers)
rem   env.cmd vc80             the portable VC++ 2005 SP1 in toolchain\msvc8sp1, x86
rem
rem v145: cl, link, lib, rc and mt of the newest MSVC 14.5x toolset and the Windows SDK, through
rem the official vcvarsall.bat. Any edition works (Build Tools, Community, Professional,
rem Enterprise) with the "MSVC v145 - VS 2026 C++ x64/x86 build tools" component; the launcher
rem also needs "C++ MFC for latest v145 build tools (x86 & x64)" (docs\INSTALL.md).
rem On a 64-bit Windows the 64-bit hosted compiler is used: the /LTCG links of the big exes need
rem more than 4 GB. OPENVSRO_VS=<install folder> picks an installation instead of the newest one.
rem
rem vc80: the compiler of the original binaries, fetched by toolchain\fetch_msvc8.ps1.
rem
rem Calling this file again for the same toolchain in a shell only reloads toolchain\local.cmd;
rem for another toolchain use a new shell (build.cmd always does).
set "OPENVSRO_TC=%~1"
set "OPENVSRO_ARCH=%~2"
if "%OPENVSRO_TC%"=="" set "OPENVSRO_TC=v145"
if "%OPENVSRO_ARCH%"=="" set "OPENVSRO_ARCH=x86"
if /i "%OPENVSRO_ENV%"=="%OPENVSRO_TC%-%OPENVSRO_ARCH%" goto local
if /i "%OPENVSRO_TC%"=="vc80" goto vc80
if /i not "%OPENVSRO_TC%"=="v145" (
    echo [env.cmd] Unknown toolset "%OPENVSRO_TC%": v145 or vc80.
    exit /b 1
)
if /i "%OPENVSRO_ARCH%"=="x86" goto v145
if /i "%OPENVSRO_ARCH%"=="x64" goto v145
echo [env.cmd] Unknown architecture "%OPENVSRO_ARCH%": x86 or x64.
exit /b 1

:vc80
if /i not "%OPENVSRO_ARCH%"=="x86" (
    echo [env.cmd] The VC++ 2005 toolchain in toolchain\msvc8sp1 is x86 only.
    exit /b 1
)
set "VC8=%~dp0msvc8sp1\VC"
if not exist "%VC8%\bin\cl.exe" (
    echo [env.cmd] The VC++ 2005 SP1 toolchain is missing. Run:
    echo [env.cmd]     powershell -ExecutionPolicy Bypass -File toolchain\fetch_msvc8.ps1
    exit /b 1
)
set "PATH=%VC8%\bin;%~dp0msvc8sp1\Common7\IDE;%VC8%\PlatformSDK\Bin;%PATH%"
set "INCLUDE=%VC8%\include;%VC8%\atlmfc\include;%VC8%\PlatformSDK\Include"
set "LIB=%VC8%\lib;%VC8%\atlmfc\lib;%VC8%\PlatformSDK\Lib"
goto done

:v145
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
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "OPENVSRO_HOST=amd64"
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "OPENVSRO_HOST=amd64"
if /i "%PROCESSOR_ARCHITECTURE%"=="ARM64" set "OPENVSRO_HOST=arm64"
set "OPENVSRO_VCVARS=%OPENVSRO_HOST%_%OPENVSRO_ARCH%"
if /i "%OPENVSRO_VCVARS%"=="x86_x86" set "OPENVSRO_VCVARS=x86"
if /i "%OPENVSRO_VCVARS%"=="amd64_x64" set "OPENVSRO_VCVARS=amd64"
if /i "%OPENVSRO_VCVARS%"=="x86_x64" set "OPENVSRO_VCVARS=x86_amd64"
if /i "%OPENVSRO_VCVARS%"=="arm64_x64" set "OPENVSRO_VCVARS=arm64_amd64"
rem vcvarsall.bat runs vswhere.exe itself and expects it on PATH.
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
call "%OPENVSRO_VS%\VC\Auxiliary\Build\vcvarsall.bat" %OPENVSRO_VCVARS% >nul
where cl >nul 2>nul || (
    echo [env.cmd] vcvarsall.bat %OPENVSRO_VCVARS% of "%OPENVSRO_VS%" did not put cl.exe on PATH.
    exit /b 1
)
rem MFC (the launcher): when the newest toolset has none, the one of an older v14x toolset of the
rem same installation is used (its libraries link with a newer compiler); better is the component
rem named above.
if exist "%VCToolsInstallDir%atlmfc\lib\x86\nafxcw.lib" goto done
set "OPENVSRO_MFC="
for /d %%d in ("%VCToolsInstallDir%..\14.*") do if exist "%%~fd\atlmfc\lib\x86\nafxcw.lib" set "OPENVSRO_MFC=%%~fd\atlmfc"
if not defined OPENVSRO_MFC goto done
set "INCLUDE=%INCLUDE%;%OPENVSRO_MFC%\include"
set "LIB=%LIB%;%OPENVSRO_MFC%\lib\%OPENVSRO_ARCH%"

:done
set "OPENVSRO_ENV=%OPENVSRO_TC%-%OPENVSRO_ARCH%"

:local
rem Machine specific paths written by tools\setup.ps1 (DXSDK_LIB for the client link,
rem optional CLIENT_RES / LAUNCHER_RES for the original resources).
if exist "%~dp0local.cmd" call "%~dp0local.cmd"
exit /b 0
