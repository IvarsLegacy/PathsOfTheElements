# Builds the Skyrim 1.7 beta of Pfade.dll: the same sources against alandtse's CommonLibSSE-NG (22.x, knows 1.7.104 and the
# format-5 Address Library), in its own work folder so the normal SE/AE build stays untouched.
#   powershell -File tools/build17.ps1 [-BuildDir <folder>]
#   COMMONLIB17_PATH   CommonLibSSE-NG checkout (default C:/SkyrimMods/lib/commonlibsse-ng-alandtse)
param([string]$BuildDir = (Join-Path $env:TEMP 'PfadeDll-build17'))
$ErrorActionPreference = 'Stop'
$proj = (Resolve-Path "$PSScriptRoot\..").Path
$lib = if ($env:COMMONLIB17_PATH) { $env:COMMONLIB17_PATH } else { 'C:/SkyrimMods/lib/commonlibsse-ng-alandtse' }
if (-not (Test-Path "$lib\xmake.lua")) { throw "CommonLibSSE-NG for 1.7 not found: $lib" }
New-Item -ItemType Directory -Force $BuildDir | Out-Null
Copy-Item "$proj\native\build17\xmake.lua" "$BuildDir\xmake.lua" -Force
if (Test-Path "$BuildDir\src") { Remove-Item "$BuildDir\src" -Recurse -Force }
Copy-Item "$proj\native\src" "$BuildDir\src" -Recurse
if (Test-Path 'C:\SkyrimMods\tools\xmake') { $env:PATH = "C:\SkyrimMods\tools\xmake;$env:PATH" }
if (-not $env:CURL_CA_BUNDLE -and (Test-Path 'G:\HeartboundVoice\ca-bundle.pem')) { $env:CURL_CA_BUNDLE = 'G:\HeartboundVoice\ca-bundle.pem' }
$env:COMMONLIB_PATH = $lib -replace '\\', '/'
$env:XSE_TES5_MODS_PATH = "$BuildDir\install"   # the library's rule installs after every build: keep it out of the game
$env:XMAKE_COLORTERM = 'nocolor'
$log = "$BuildDir\build.log"
Push-Location $BuildDir
try {
    $ErrorActionPreference = 'Continue'
    xmake f -P . -p windows -a x64 -m release --skyrim_vr=n -y *> $log
    xmake -P . -y *>> $log
    $code = $LASTEXITCODE
} finally { Pop-Location }
if ($code) { Get-Content $log | Where-Object { $_ -match 'error' } | Select-Object -First 30; Write-Output 'BUILD FAILED'; exit 1 }
Get-Item "$BuildDir\build\windows\x64\release\Pfade.dll" | Select-Object FullName, Length, LastWriteTime | Format-List
