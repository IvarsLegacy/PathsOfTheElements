# Builds Pfade.dll. Usage: powershell -File Build.ps1 [-BuildDir <folder>]
param([string]$BuildDir = (Join-Path $env:TEMP 'PfadeDll-build'))
$ErrorActionPreference = 'Stop'
# CommonLibSSE-NG 14.0.0, built without account names in its file names (see SKYRIM-HANDBUCH, Atlantis 26.12.)
$Sdk = 'C:\SkyrimMods\lib\commonlibsse-ng-14.0.0\sdk'; $Prebuilt = 'C:\SkyrimMods\lib\commonlibsse-ng-14.0.0\build'
& 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null
$ninja = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'
& 'C:\Program Files\CMake\bin\cmake.exe' -S $PSScriptRoot -B $BuildDir -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" '-DCMAKE_BUILD_TYPE=Release' "-DCOMMONLIB_SDK=$Sdk" "-DCOMMONLIB_PREBUILT=$Prebuilt" | Out-Null
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& 'C:\Program Files\CMake\bin\cmake.exe' --build $BuildDir --parallel 6
exit $LASTEXITCODE
