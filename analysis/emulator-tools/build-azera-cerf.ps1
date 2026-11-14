# Experimental host-only build. The original ROM/backup folders are not modified.
$ErrorActionPreference = 'Stop'
$taskToolsRoot = $PSScriptRoot
$taskSourceRoot = Join-Path $taskToolsRoot 'cerf-source'
$taskVswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$taskMsbuild = & $taskVswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (!$taskMsbuild) { throw 'Installed Visual Studio MSBuild was not found.' }
& $taskMsbuild (Join-Path $taskSourceRoot 'cerf.sln') /m:4 /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /p:CerfOffline=true /p:CerfExtraDefines=CERF_AZERA_OAT /p:VcpkgEnabled=false /p:VcpkgEnableManifest=false /p:VcpkgManifestInstall=false /p:UseMultiToolTask=true /p:MultiProcMaxCount=8 /p:EnforceProcessCountAcrossBuilds=true /verbosity:minimal /fileLogger "/fileLoggerParameters:LogFile=$(Join-Path $taskToolsRoot 'cerf-build.log')"
if ($LASTEXITCODE) { throw "CERF build failed ($LASTEXITCODE). See cerf-build.log." }
