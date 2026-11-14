# Build a separate opt-in trace host. Never replace the normal native-test host.
$ErrorActionPreference='Stop'
$taskTraceRoot=Join-Path $PSScriptRoot 'speech-trace-host'
$taskTraceObjects=Join-Path $PSScriptRoot 'speech-trace-obj'
$taskVswhere='C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$taskMsbuild=& $taskVswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if(!$taskMsbuild){throw 'MSBuild not found'}
$taskNormalBinary=Join-Path $PSScriptRoot 'cerf-source/build/Release/Win32/cerf.exe'
$taskOriginalHash=(Get-FileHash -LiteralPath $taskNormalBinary).Hash
& $taskMsbuild (Join-Path $PSScriptRoot 'cerf-source/cerf.sln') /m:4 /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /p:CerfOffline=true /p:CerfExtraDefines=CERF_AZERA_OAT /p:VcpkgEnabled=false /p:VcpkgEnableManifest=false /p:VcpkgManifestInstall=false /p:UseMultiToolTask=true /p:MultiProcMaxCount=8 /p:EnforceProcessCountAcrossBuilds=true "/p:OutDir=$taskTraceRoot\" "/p:IntDir=$taskTraceObjects\" /verbosity:minimal
if($LASTEXITCODE){throw "Diagnostic build failed ($LASTEXITCODE)"}
if((Get-FileHash -LiteralPath $taskNormalBinary).Hash -ne $taskOriginalHash){throw 'Normal host changed during isolated build'}
Get-FileHash -LiteralPath (Join-Path $taskTraceRoot 'cerf.exe')
