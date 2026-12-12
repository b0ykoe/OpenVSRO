<#
.SYNOPSIS
    One-time setup of a build environment for this repository.

.DESCRIPTION
    Checks the compiler and puts everything else the build needs inside the repository
    folder, so no hard-coded path is involved:

      1. Visual Studio 2026   the C++ compiler: any edition with the "MSVC v145 - VS 2026 C++
                              x64/x86 build tools" component, and "C++ MFC for latest v145
                              build tools (x86 & x64)" for the launcher. Installed with the
                              Visual Studio Installer (this script only checks it, see
                              docs\INSTALL.md); toolchain\env.cmd finds it with vswhere.
         toolchain\ninja      the Ninja build tool build.cmd runs (toolchain\fetch_ninja.ps1)
      2. toolchain\dxsdk      a directory junction to your DirectX SDK install (the client link
                              needs d3d9.lib / d3dx9.lib / dsound.lib / ddraw.lib / dxguid.lib;
                              the headers are already in ThirdParty\DirectX)
      3. toolchain\local.cmd  the machine specific variables (DXSDK_LIB and, with -Originals,
                              CLIENT_RES / LAUNCHER_RES); toolchain\env.cmd calls it, so both
                              the command line build and the IDE projects see them

    With -Originals it also finds the original executables whose resources the client and the
    launcher builds copy. No original data is stored in the repository. The keys of the servers
    are not part of the build: they are read at run time from Server.cfg (docs\INSTALL.md,
    tools\gen_silk_constants.py and tools\gen_certify_constants.py).

.PARAMETER DxSdk
    The DirectX SDK install folder. Found automatically when omitted (DXSDK_DIR, then the
    "Microsoft DirectX SDK*" folders under Program Files).

.PARAMETER Originals
    One or more folders holding your own original binaries (sro_client.exe, silkroad.exe).
    Every folder is searched for every file, so several folders can be passed together. Each
    file is optional; whatever is found is used.

.PARAMETER SkipToolchain
    Do not download Ninja, even when toolchain\ninja is missing.

.PARAMETER Vc80
    Also fetch the portable VC++ 2005 SP1 compiler of the original binaries
    (toolchain\fetch_msvc8.ps1, about 300 MB) for build.cmd TOOLSET=vc80.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tools\setup.ps1

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tools\setup.ps1 -Originals D:\vSRO\originals
#>
[CmdletBinding()]
param(
    [string] $DxSdk,
    [string[]] $Originals,
    [switch] $SkipToolchain,
    [switch] $Vc80
)

$ErrorActionPreference = 'Stop'
$here      = Split-Path -Parent $MyInvocation.MyCommand.Path
$root      = Split-Path -Parent $here
$toolchain = Join-Path $root 'toolchain'

function Write-Head($text) { Write-Host ''; Write-Host "==> $text" -ForegroundColor Cyan }
function Write-Good($text) { Write-Host "    [ok]   $text" -ForegroundColor Green }
function Write-Skip($text) { Write-Host "    [--]   $text" -ForegroundColor Yellow }
function Write-Fail($text) { Write-Host "    [!!]   $text" -ForegroundColor Red }

function Find-Original($folders, $name) {
    foreach ($f in $folders) {
        $p = Join-Path $f $name
        if (Test-Path $p) { return (Resolve-Path $p).Path }
    }
    return $null
}

$summary = New-Object System.Collections.ArrayList

# ---------------------------------------------------------------- 1. the compiler
Write-Head 'Visual Studio 2026 C++ toolchain (MSVC v145, x86)'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = $null
if (Test-Path $vswhere) {
    $vs = & $vswhere -latest -products * -version '[18.0,19.0)' `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
}
if ($vs) {
    Write-Good "Visual Studio 2026 C++ build tools: $vs"
    $mfc = & $vswhere -latest -products * -version '[18.0,19.0)' `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        Microsoft.VisualStudio.Component.VC.ATLMFC -property installationPath
    if ($mfc) {
        Write-Good 'C++ MFC for the v145 build tools (the launcher)'
    } else {
        Write-Fail 'C++ MFC for the v145 build tools is missing: the launcher cannot be built'
        Write-Host '           Visual Studio Installer > Modify > Individual components >'
        Write-Host '           "C++ MFC for latest v145 build tools (x86 & x64)" (docs\INSTALL.md).'
        [void]$summary.Add('build.cmd launcher needs the MFC component of Visual Studio 2026')
    }
} else {
    Write-Fail 'no Visual Studio 2026 with the "MSVC v145 - VS 2026 C++ x64/x86 build tools" found'
    Write-Host '           Install Visual Studio 2026 or the Build Tools for Visual Studio 2026 with'
    Write-Host '           the "Desktop development with C++" workload and the MFC component, then'
    Write-Host '           run this script again (docs\INSTALL.md).'
    [void]$summary.Add('nothing can be built until Visual Studio 2026 with the C++ tools is installed')
}

$cl80 = Join-Path $toolchain 'msvc8sp1\VC\bin\cl.exe'
if ($Vc80 -and -not (Test-Path $cl80)) {
    Write-Head 'Visual C++ 2005 SP1 toolchain (build.cmd TOOLSET=vc80)'
    Write-Host '    downloading (~300 MB, pinned by SHA-256) ...'
    & (Join-Path $toolchain 'fetch_msvc8.ps1')
    if (-not (Test-Path $cl80)) { throw 'the toolchain download did not produce VC\bin\cl.exe' }
}
if (Test-Path $cl80) { Write-Good 'toolchain\msvc8sp1 is present (build.cmd TOOLSET=vc80)' }

Write-Head 'Ninja build tool (build.cmd)'
$ninja = Join-Path $toolchain 'ninja\ninja.exe'
if (Test-Path $ninja) {
    Write-Good 'toolchain\ninja is present'
} elseif ($SkipToolchain) {
    Write-Skip 'toolchain\ninja is missing (-SkipToolchain)'
} else {
    & (Join-Path $toolchain 'fetch_ninja.ps1')
    if (-not (Test-Path $ninja)) { throw 'the Ninja download did not produce ninja.exe' }
    Write-Good 'toolchain\ninja fetched'
}

# ---------------------------------------------------------------- 2. the DirectX SDK
Write-Head 'DirectX SDK (client link libraries)'
$candidates = New-Object System.Collections.ArrayList
if ($DxSdk)          { [void]$candidates.Add($DxSdk) }
if ($env:DXSDK_DIR)  { [void]$candidates.Add($env:DXSDK_DIR) }
foreach ($pf in @($env:ProgramFiles, ${env:ProgramFiles(x86)})) {
    if (-not $pf) { continue }
    try {
        Get-ChildItem -Path $pf -Directory -Filter 'Microsoft DirectX SDK*' -ErrorAction Stop |
            Sort-Object Name -Descending |
            ForEach-Object { [void]$candidates.Add($_.FullName) }
    } catch { }
}

$sdk = $null
foreach ($c in $candidates) {
    $c = $c.TrimEnd('\')
    if (Test-Path (Join-Path $c 'Lib\x86\d3d9.lib')) { $sdk = $c; break }
}

$link = Join-Path $toolchain 'dxsdk'
if ($sdk) {
    if (Test-Path $link) { & cmd /c rmdir "$link" 2>$null }      # a junction: removes the link only
    New-Item -ItemType Junction -Path $link -Target $sdk | Out-Null
    Write-Good "toolchain\dxsdk -> $sdk"
} else {
    Write-Fail 'no DirectX SDK with Lib\x86\d3d9.lib found'
    Write-Host '           Install the August 2009 SDK (DXSDK_Aug09.exe) with the'
    Write-Host '           "DirectX Symbol Files" feature enabled, then run this script again,'
    Write-Host '           or pass -DxSdk "<install folder>". See docs\INSTALL.md.'
    [void]$summary.Add('the client cannot be linked until the DirectX SDK is set up')
}

# ---------------------------------------------------------------- 3. keys from your originals
$clientRes = $null
$launcherRes = $null
if ($Originals) {
    Write-Head 'Resources from your own original binaries'
    # "powershell -File" hands a comma separated list over as one string: split it again.
    $Originals = @($Originals | ForEach-Object { $_ -split '[;,]' } |
                   ForEach-Object { $_.Trim() } | Where-Object { $_ })
    foreach ($o in $Originals) {
        if (-not (Test-Path $o)) { throw "-Originals folder not found: $o" }
    }
    $clientRes = Find-Original $Originals 'sro_client.exe'
    if ($clientRes) { Write-Good 'sro_client.exe supplies the client resources (CLIENT_RES)' }
    $launcherRes = Find-Original $Originals 'silkroad.exe'
    if ($launcherRes) { Write-Good 'silkroad.exe supplies the launcher resources (LAUNCHER_RES)' }
}

# ---------------------------------------------------------------- 4. toolchain\local.cmd
Write-Head 'toolchain\local.cmd'
$lines = New-Object System.Collections.ArrayList
[void]$lines.Add('@echo off')
[void]$lines.Add('rem Written by tools\setup.ps1. Machine specific, never committed.')
[void]$lines.Add('rem toolchain\env.cmd calls this file, so build.cmd and the IDE projects see the values.')
if ($sdk)         { [void]$lines.Add('set "DXSDK_LIB=%~dp0dxsdk\Lib\x86"') }
if ($clientRes)   { [void]$lines.Add("set `"CLIENT_RES=$clientRes`"") }
if ($launcherRes) { [void]$lines.Add("set `"LAUNCHER_RES=$launcherRes`"") }
$local = Join-Path $toolchain 'local.cmd'
Set-Content -Path $local -Value $lines -Encoding ASCII
Write-Good "written ($($lines.Count - 3) variable(s))"

# ---------------------------------------------------------------- 5. check
Write-Head 'Check'
if ($vs) {
    $env_cmd = Join-Path $toolchain 'env.cmd'
    $banner = (& cmd /c "call `"$env_cmd`" >nul && cl 2>&1" | Select-Object -First 1)
    if ($banner) { Write-Good $banner.Trim() } else { Write-Fail 'toolchain\env.cmd did not set up cl' }
}
Write-Host ''
Write-Host 'Build from the command line:' -ForegroundColor Cyan
Write-Host '    build.cmd                 the libraries'
Write-Host '    build.cmd servers         every server exe'
Write-Host '    build.cmd gameserver      SR_GameServer.exe'
Write-Host '    build.cmd gfxfilemanager launcher client'
Write-Host ''
Write-Host 'Or open OpenVSRO.sln in Visual Studio 2026 or Rider.' -ForegroundColor Cyan
foreach ($s in $summary) { Write-Host "Note: $s" -ForegroundColor Yellow }
