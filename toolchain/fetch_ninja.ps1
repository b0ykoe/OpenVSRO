# Downloads the Ninja build tool into toolchain\ninja (one exe, nothing is installed).
# The release archive is pinned by SHA-256.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # the PS 5.1 progress bar makes downloads ~100x slower
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$dst  = Join-Path $here 'ninja'
$url  = 'https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip'
$sha  = 'f550fec705b6d6ff58f2db3c374c2277a37691678d6aba463adcbb129108467a'

# Windows' own curl/tar by full path: from Git Bash, GNU tar comes first on PATH.
$curl = Join-Path $env:SystemRoot 'System32\curl.exe'
$tar  = Join-Path $env:SystemRoot 'System32\tar.exe'

New-Item -ItemType Directory -Force $dst | Out-Null
$zip = Join-Path $dst 'ninja-win.zip'
& $curl -sSL -o $zip $url
if ($LASTEXITCODE) { throw "download failed: $url" }
$h = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
if ($h -ne $sha) { Remove-Item $zip; throw "SHA-256 mismatch for ninja-win.zip: $h" }
& $tar -xf $zip -C $dst
if ($LASTEXITCODE) { throw "extracting $zip failed" }
Remove-Item $zip
& (Join-Path $dst 'ninja.exe') --version
Write-Host "OK: ninja in $dst"
