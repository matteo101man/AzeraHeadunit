# Private radio tuner peer built from an isolated source copy; never replaces another host.
$ErrorActionPreference = 'Stop'
$taskRadioRoot = Join-Path $PSScriptRoot 'radio-host'
$taskRadioObjects = Join-Path $PSScriptRoot 'radio-obj'
$taskVswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$taskMsbuild = & $taskVswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (!$taskMsbuild) { throw 'MSBuild not found' }
$taskHosts = [ordered]@{
    normal = Join-Path $PSScriptRoot 'cerf-source/build/Release/Win32/cerf.exe'
    brightness = Join-Path $PSScriptRoot 'brightness-host/cerf.exe'
    vehicle = Join-Path $PSScriptRoot 'vehicle-host/cerf.exe'
}
$taskBefore = @{}
foreach ($k in $taskHosts.Keys) { $taskBefore[$k] = (Get-FileHash -LiteralPath $taskHosts[$k] -Algorithm SHA256).Hash }
& $taskMsbuild (Join-Path $PSScriptRoot 'radio-source/cerf.sln') /m:4 /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /p:CerfOffline=true '/p:CerfExtraDefines=CERF_AZERA_OAT%3BCERF_AZERA_BRIGHTNESS_PEER%3BCERF_AZERA_VEHICLE_PEER%3BCERF_AZERA_RADIO_PEER' /p:VcpkgEnabled=false /p:VcpkgEnableManifest=false /p:VcpkgManifestInstall=false /p:UseMultiToolTask=true /p:MultiProcMaxCount=8 /p:EnforceProcessCountAcrossBuilds=true "/p:OutDir=$taskRadioRoot\" "/p:IntDir=$taskRadioObjects\" /verbosity:minimal
if ($LASTEXITCODE) { throw "Private radio host build failed ($LASTEXITCODE)" }
foreach ($k in $taskHosts.Keys) {
    if ((Get-FileHash -LiteralPath $taskHosts[$k] -Algorithm SHA256).Hash -ne $taskBefore[$k]) { throw "$k host changed during private radio build" }
}
$taskPrivateBinary = Join-Path $taskRadioRoot 'cerf.exe'
$taskReport = [ordered]@{
    passed = $true
    scope = 'Isolated private host built from radio-source copy: vehicle peer plus a radio tuner MIM peer answering 49/4A/24/25/27/28/29/2A and RSOURCE/RPOWEROFF control events; native API and physical tuner not tested by build'
    otherHostsUnchanged = $true
    normalHostSHA256 = $taskBefore['normal'].ToLowerInvariant()
    brightnessHostSHA256 = $taskBefore['brightness'].ToLowerInvariant()
    vehicleHostSHA256 = $taskBefore['vehicle'].ToLowerInvariant()
    privateHostSHA256 = (Get-FileHash -LiteralPath $taskPrivateBinary -Algorithm SHA256).Hash.ToLowerInvariant()
    privateHost = $taskPrivateBinary
    producerSHA256 = (Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash.ToLowerInvariant()
    sourceFilesSHA256 = [ordered]@{}
}
foreach ($taskRelativeSource in @('radio-source/cerf/socs/omap3530/omap3530_uart.cpp', 'radio-source/cerf/socs/omap3530/azera_vehicle_peer.h', 'radio-source/cerf/socs/omap3530/azera_micom_preview.h',
    'radio-source/cerf/socs/omap3530/omap3530_mcspi1.cpp', 'radio-source/cerf/socs/omap3530/omap3530_mcspi1.h',
    'radio-source/cerf/socs/omap3530/omap3530_dss.cpp', 'radio-source/cerf/socs/omap3530/omap3530_dss.h',
    'radio-source/cerf/socs/omap3530/omap3530_dss_renderer.cpp',
    'radio-source/cerf/socs/raster_scan_peripheral.cpp', 'radio-source/cerf/socs/raster_scan_peripheral.h',
    'radio-source/cerf/boot/guest_additions_injector.cpp', 'radio-source/cerf/tracing/azera_private/brightness_guest_bootstrap.cpp')) {
    $taskReport.sourceFilesSHA256[$taskRelativeSource] = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot $taskRelativeSource) -Algorithm SHA256).Hash.ToLowerInvariant()
}
$taskReportJson = $taskReport | ConvertTo-Json -Depth 5
[System.IO.File]::WriteAllText((Join-Path $taskRadioRoot 'radio-build-validation.json'), $taskReportJson + [Environment]::NewLine, (New-Object System.Text.UTF8Encoding($false)))
$taskReport | ConvertTo-Json -Depth 5
