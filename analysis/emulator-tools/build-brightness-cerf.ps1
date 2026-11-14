# Private synthetic brightness peer; never replace the normal host executable.
$ErrorActionPreference = 'Stop'
$taskBrightnessRoot = Join-Path $PSScriptRoot 'brightness-host'
$taskBrightnessObjects = Join-Path $PSScriptRoot 'brightness-obj'
$taskVswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$taskMsbuild = & $taskVswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (!$taskMsbuild) { throw 'MSBuild not found' }
$taskNormalBinary = Join-Path $PSScriptRoot 'cerf-source/build/Release/Win32/cerf.exe'
$taskNormalHash = (Get-FileHash -LiteralPath $taskNormalBinary -Algorithm SHA256).Hash
# Escape the semicolon for MSBuild's property argument parser.
& $taskMsbuild (Join-Path $PSScriptRoot 'cerf-source/cerf.sln') /m:4 /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /p:CerfOffline=true '/p:CerfExtraDefines=CERF_AZERA_OAT%3BCERF_AZERA_BRIGHTNESS_PEER' /p:VcpkgEnabled=false /p:VcpkgEnableManifest=false /p:VcpkgManifestInstall=false /p:UseMultiToolTask=true /p:MultiProcMaxCount=8 /p:EnforceProcessCountAcrossBuilds=true "/p:OutDir=$taskBrightnessRoot\" "/p:IntDir=$taskBrightnessObjects\" /verbosity:minimal
if ($LASTEXITCODE) { throw "Private brightness host build failed ($LASTEXITCODE)" }
$taskAfterHash = (Get-FileHash -LiteralPath $taskNormalBinary -Algorithm SHA256).Hash
if ($taskAfterHash -ne $taskNormalHash) { throw 'Normal host changed during private brightness build' }
$taskPrivateBinary = Join-Path $taskBrightnessRoot 'cerf.exe'
$taskReport = [ordered]@{
    passed = $true
    scope = 'Isolated private host build with a synthetic brightness peer; native API and physical panel not tested by build'
    normalHostUnchanged = $true
    normalHostSHA256 = $taskNormalHash.ToLowerInvariant()
    privateHostSHA256 = (Get-FileHash -LiteralPath $taskPrivateBinary -Algorithm SHA256).Hash.ToLowerInvariant()
    privateHost = $taskPrivateBinary
    producerSHA256 = (Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash.ToLowerInvariant()
    sourceFilesSHA256 = [ordered]@{}
}
foreach ($taskRelativeSource in @('cerf-source/cerf/socs/omap3530/omap3530_mcspi1.cpp', 'cerf-source/cerf/socs/omap3530/omap3530_mcspi1.h',
    'cerf-source/cerf/socs/omap3530/omap3530_dss.cpp', 'cerf-source/cerf/socs/omap3530/omap3530_dss.h',
    'cerf-source/cerf/socs/omap3530/omap3530_dss_renderer.cpp',
    'cerf-source/cerf/socs/raster_scan_peripheral.cpp', 'cerf-source/cerf/socs/raster_scan_peripheral.h',
    'cerf-source/cerf/boot/guest_additions_injector.cpp', 'cerf-source/cerf/tracing/azera_private/brightness_guest_bootstrap.cpp')) {
    $taskReport.sourceFilesSHA256[$taskRelativeSource] = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot $taskRelativeSource) -Algorithm SHA256).Hash.ToLowerInvariant()
}
$taskReportJson = $taskReport | ConvertTo-Json -Depth 5
[System.IO.File]::WriteAllText((Join-Path $taskBrightnessRoot 'brightness-build-validation.json'), $taskReportJson + [Environment]::NewLine, (New-Object System.Text.UTF8Encoding($false)))
$taskReport | ConvertTo-Json -Depth 5
