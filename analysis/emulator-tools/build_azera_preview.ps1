$ErrorActionPreference = 'Stop'
$sourceRoot = Join-Path $PSScriptRoot 'cerf-source'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$buildExe = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild/**/Bin/MSBuild.exe' | Select-Object -First 1
if (-not $buildExe) { throw 'Visual Studio MSBuild was not found.' }
$emulatorExe = [System.IO.Path]::GetFullPath((Join-Path $sourceRoot 'build/Release/Win32/cerf.exe'))
foreach ($running in Get-Process -Name cerf -ErrorAction SilentlyContinue) {
    if ($running.Path -eq $emulatorExe) { throw 'Stop the Azera preview before rebuilding it.' }
}
& $buildExe (Join-Path $sourceRoot 'cerf.sln') /p:Configuration=Release /p:Platform=Win32 /p:VcpkgEnableManifest=false /p:CerfOffline=true /p:CerfExtraDefines=CERF_AZERA_OAT /m /v:minimal
if ($LASTEXITCODE -ne 0) { throw "Azera preview build failed ($LASTEXITCODE)." }
