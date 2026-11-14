# Private Parrot COM4 peer (plus radio/vehicle peers) built from an isolated source copy; never replaces another host.
$ErrorActionPreference = 'Stop'
$taskRadioRoot = Join-Path $PSScriptRoot 'parrot-host'
$taskRadioObjects = Join-Path $PSScriptRoot 'parrot-obj'
$taskVswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$taskMsbuild = & $taskVswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (!$taskMsbuild) { throw 'MSBuild not found' }
$taskHosts = [ordered]@{
    normal = Join-Path $PSScriptRoot 'cerf-source/build/Release/Win32/cerf.exe'
    brightness = Join-Path $PSScriptRoot 'brightness-host/cerf.exe'
    vehicle = Join-Path $PSScriptRoot 'vehicle-host/cerf.exe'
    radio = Join-Path $PSScriptRoot 'radio-host/cerf.exe'
}
$taskBefore = @{}
foreach ($k in $taskHosts.Keys) { $taskBefore[$k] = (Get-FileHash -LiteralPath $taskHosts[$k] -Algorithm SHA256).Hash }
& $taskMsbuild (Join-Path $PSScriptRoot 'parrot-source/cerf.sln') /m:4 /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /p:CerfOffline=true '/p:CerfExtraDefines=CERF_AZERA_OAT%3BCERF_AZERA_BRIGHTNESS_PEER%3BCERF_AZERA_VEHICLE_PEER%3BCERF_AZERA_RADIO_PEER%3BCERF_AZERA_PARROT_PEER' /p:VcpkgEnabled=false /p:VcpkgEnableManifest=false /p:VcpkgManifestInstall=false /p:UseMultiToolTask=true /p:MultiProcMaxCount=8 /p:EnforceProcessCountAcrossBuilds=true "/p:OutDir=$taskRadioRoot\" "/p:IntDir=$taskRadioObjects\" /verbosity:minimal
if ($LASTEXITCODE) { throw "Private Parrot host build failed ($LASTEXITCODE)" }
foreach ($k in $taskHosts.Keys) {
    if ((Get-FileHash -LiteralPath $taskHosts[$k] -Algorithm SHA256).Hash -ne $taskBefore[$k]) { throw "$k host changed during private Parrot build" }
}
$taskPrivateBinary = Join-Path $taskRadioRoot 'cerf.exe'
$taskReport = [ordered]@{
    passed = $true
    scope = 'Isolated private host built from parrot-source copy: radio/vehicle peers plus a rules-file driven COM4 Parrot CK5050P peer (CERF_AZERA_PARROT_SCRIPT); not a physical module'
    otherHostsUnchanged = $true
    normalHostSHA256 = $taskBefore['normal'].ToLowerInvariant()
    brightnessHostSHA256 = $taskBefore['brightness'].ToLowerInvariant()
    vehicleHostSHA256 = $taskBefore['vehicle'].ToLowerInvariant()
    radioHostSHA256 = $taskBefore['radio'].ToLowerInvariant()
    privateHostSHA256 = (Get-FileHash -LiteralPath $taskPrivateBinary -Algorithm SHA256).Hash.ToLowerInvariant()
    privateHost = $taskPrivateBinary
    producerSHA256 = (Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash.ToLowerInvariant()
    sourceFilesSHA256 = [ordered]@{}
}
foreach ($taskRelativeSource in @('parrot-source/cerf/socs/omap3530/omap3530_uart.cpp', 'parrot-source/cerf/socs/omap3530/azera_vehicle_peer.h', 'parrot-source/cerf/socs/omap3530/azera_micom_preview.h', 'parrot-source/cerf/socs/omap3530/azera_parrot_peer.h', 'parrot-source/cerf/socs/omap3530/omap3530_gpio_bus.h', 'parrot-source/cerf/socs/omap3530/omap3530_prcm_stub_block.h',
    'parrot-source/cerf/socs/omap3530/omap3530_mcspi1.cpp', 'parrot-source/cerf/socs/omap3530/omap3530_mcspi1.h',
    'parrot-source/cerf/socs/omap3530/omap3530_dss.cpp', 'parrot-source/cerf/socs/omap3530/omap3530_dss.h',
    'parrot-source/cerf/socs/omap3530/omap3530_dss_renderer.cpp',
    'parrot-source/cerf/socs/raster_scan_peripheral.cpp', 'parrot-source/cerf/socs/raster_scan_peripheral.h',
    'parrot-source/cerf/boot/guest_additions_injector.cpp', 'parrot-source/cerf/tracing/azera_private/brightness_guest_bootstrap.cpp')) {
    $taskReport.sourceFilesSHA256[$taskRelativeSource] = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot $taskRelativeSource) -Algorithm SHA256).Hash.ToLowerInvariant()
}
$taskReportJson = $taskReport | ConvertTo-Json -Depth 5
[System.IO.File]::WriteAllText((Join-Path $taskRadioRoot 'parrot-build-validation.json'), $taskReportJson + [Environment]::NewLine, (New-Object System.Text.UTF8Encoding($false)))
$taskReport | ConvertTo-Json -Depth 5
