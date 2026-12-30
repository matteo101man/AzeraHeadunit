# Unified 1:1 Hyundai Azera HG CERF host built from isolated azera-unified-source copy.
# Never modifies or replaces any existing pinned host (normal, brightness, vehicle, radio, parrot).
$ErrorActionPreference = 'Stop'

$taskUnifiedRoot    = Join-Path $PSScriptRoot 'azera-unified-host'
$taskUnifiedObjects = Join-Path $PSScriptRoot 'azera-unified-obj'
$taskVswhere        = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$taskMsbuild        = & $taskVswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (!$taskMsbuild) { throw 'MSBuild not found' }

$taskHosts = [ordered]@{
    normal     = Join-Path $PSScriptRoot 'cerf-source/build/Release/Win32/cerf.exe'
    brightness = Join-Path $PSScriptRoot 'brightness-host/cerf.exe'
    vehicle    = Join-Path $PSScriptRoot 'vehicle-host/cerf.exe'
    radio      = Join-Path $PSScriptRoot 'radio-host/cerf.exe'
    parrot     = Join-Path $PSScriptRoot 'parrot-host/cerf.exe'
}

$taskBefore = @{}
foreach ($k in $taskHosts.Keys) {
    if (!(Test-Path -LiteralPath $taskHosts[$k])) { throw "Expected pinned host missing: $($taskHosts[$k])" }
    $taskBefore[$k] = (Get-FileHash -LiteralPath $taskHosts[$k] -Algorithm SHA256).Hash
}

New-Item -ItemType Directory -Force -Path $taskUnifiedRoot | Out-Null
New-Item -ItemType Directory -Force -Path $taskUnifiedObjects | Out-Null

$taskExtraDefines = 'CERF_AZERA_OAT%3BCERF_AZERA_BRIGHTNESS_PEER%3BCERF_AZERA_VEHICLE_PEER%3BCERF_AZERA_RADIO_PEER%3BCERF_AZERA_PARROT_PEER%3BCERF_AZERA_UNIFIED'

& $taskMsbuild (Join-Path $PSScriptRoot 'azera-unified-source/cerf.sln') `
    /m:4 `
    /p:Configuration=Release `
    /p:Platform=Win32 `
    /p:PlatformToolset=v143 `
    /p:CerfOffline=true `
    "/p:CerfExtraDefines=$taskExtraDefines" `
    /p:VcpkgEnabled=false `
    /p:VcpkgEnableManifest=false `
    /p:VcpkgManifestInstall=false `
    /p:UseMultiToolTask=true `
    /p:MultiProcMaxCount=8 `
    /p:EnforceProcessCountAcrossBuilds=true `
    "/p:OutDir=$taskUnifiedRoot\" `
    "/p:IntDir=$taskUnifiedObjects\" `
    /verbosity:minimal
if ($LASTEXITCODE) { throw "Unified Azera host build failed ($LASTEXITCODE)" }

foreach ($k in $taskHosts.Keys) {
    $afterHash = (Get-FileHash -LiteralPath $taskHosts[$k] -Algorithm SHA256).Hash
    if ($afterHash -ne $taskBefore[$k]) { throw "$k host changed during unified Azera build" }
}

$taskDbSrc = Join-Path $PSScriptRoot 'cerf-source/build/Release/Win32/db.json'
$taskDbDst = Join-Path $taskUnifiedRoot 'db.json'
if ((Test-Path -LiteralPath $taskDbSrc) -and !(Test-Path -LiteralPath $taskDbDst)) {
    Copy-Item -LiteralPath $taskDbSrc -Destination $taskDbDst
}

$taskUnifiedBinary = Join-Path $taskUnifiedRoot 'cerf.exe'
$taskReport = [ordered]@{
    passed               = $true
    scope                = 'Unified 1:1 Hyundai Azera HG CERF host (azera-unified-source): OAT + brightness/Digen SPITOUCH + vehicle + radio + Parrot COM4 + HSMMC1 moviNAND eMMC (PIO+SDMA, CoW/RW) + 219 PADCONF reset seeds + AKM AK5701 McSPI1 CS0/GPIO27 + McBSP1/2 zero/square mic fixture + ADV7180 I2C2 0x21 (GPIO149/186) + OMAP3530 ISP 0x480BC000 (IRQ 24, YUV422 color bars)'
    defines              = @('CERF_AZERA_OAT', 'CERF_AZERA_BRIGHTNESS_PEER', 'CERF_AZERA_VEHICLE_PEER', 'CERF_AZERA_RADIO_PEER', 'CERF_AZERA_PARROT_PEER', 'CERF_AZERA_UNIFIED')
    otherHostsUnchanged  = $true
    normalHostSHA256     = $taskBefore['normal'].ToLowerInvariant()
    brightnessHostSHA256 = $taskBefore['brightness'].ToLowerInvariant()
    vehicleHostSHA256    = $taskBefore['vehicle'].ToLowerInvariant()
    radioHostSHA256      = $taskBefore['radio'].ToLowerInvariant()
    parrotHostSHA256     = $taskBefore['parrot'].ToLowerInvariant()
    unifiedHostSHA256    = (Get-FileHash -LiteralPath $taskUnifiedBinary -Algorithm SHA256).Hash.ToLowerInvariant()
    unifiedHost          = $taskUnifiedBinary
    producerSHA256       = (Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash.ToLowerInvariant()
    sourceFilesSHA256    = [ordered]@{}
}

$taskTrackedSources = @(
    'azera-unified-source/cerf/socs/omap3530/azera_emmc_card.h',
    'azera-unified-source/cerf/socs/omap3530/omap3530_mmchs.cpp',
    'azera-unified-source/cerf/socs/omap3530/azera_padconf_init.h',
    'azera-unified-source/cerf/socs/omap3530/omap3530_sysc_padconf.cpp',
    'azera-unified-source/cerf/socs/omap3530/azera_ak5701_peer.h',
    'azera-unified-source/cerf/socs/omap3530/omap3530_mcspi1.h',
    'azera-unified-source/cerf/socs/omap3530/omap3530_mcspi1.cpp',
    'azera-unified-source/cerf/socs/omap3530/azera_adv7180_isp.h',
    'azera-unified-source/cerf/socs/omap3530/azera_adv7180_isp.cpp',
    'azera-unified-source/cerf/socs/omap3530/omap3530_i2c.h',
    'azera-unified-source/cerf/socs/omap3530/omap3530_i2c.cpp',
    'azera-unified-source/cerf/socs/omap3530/omap3530_i2c_banks.cpp',
    'azera-unified-source/cerf/socs/omap3530/omap3530_uart.cpp',
    'azera-unified-source/cerf/socs/omap3530/azera_micom_preview.h',
    'azera-unified-source/cerf/jit/arm/arm_media_space_decoder.cpp',
    'azera-unified-source/cerf/socs/omap3530/omap3530_sdma_base.h',
    'azera-unified-source/cerf/socs/omap3530/omap3530_sdma_base.cpp',
    'azera-unified-source/cerf/socs/omap3530/omap3530_sdma.cpp'
)
foreach ($rel in $taskTrackedSources) {
    $taskReport.sourceFilesSHA256[$rel] = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot $rel) -Algorithm SHA256).Hash.ToLowerInvariant()
}

$taskReportJson = $taskReport | ConvertTo-Json -Depth 5
[System.IO.File]::WriteAllText((Join-Path $taskUnifiedRoot 'unified-build-validation.json'), $taskReportJson + [Environment]::NewLine, (New-Object System.Text.UTF8Encoding($false)))
$taskReport | ConvertTo-Json -Depth 5
