# User explicitly requested repartitioning this USB. Guard its identity before erasure.
param([switch]$ResumeAfterClear)
$ErrorActionPreference = 'Stop'
$taskResultPath = Join-Path $PSScriptRoot 'repartition-result-20261007.json'
$taskPriorState = if (Test-Path -LiteralPath $taskResultPath) { Get-Content -LiteralPath $taskResultPath -Raw | ConvertFrom-Json } else { $null }
$taskStage = 'identify'
function Save-TaskState([bool]$passed, [string]$errorText = '') {
    $taskState = @{ passed = $passed; stage = $taskStage; error = $errorText; utc = [DateTime]::UtcNow.ToString('o'); targetNumber = 2; targetSerial = '0169321297915182619' }
    $taskState | ConvertTo-Json | Set-Content -LiteralPath $taskResultPath -Encoding utf8
}
try {
    Save-TaskState $false
    $taskDisk = Get-Disk -Number 2
    if ($taskDisk.BusType -ne 'USB' -or $taskDisk.Size -ne 31457280000 -or $taskDisk.SerialNumber.Trim() -ne '0169321297915182619' -or $taskDisk.IsBoot -or $taskDisk.IsSystem) {
        throw 'USB identity mismatch or system/boot disk; no erasure permitted.'
    }
    if ($ResumeAfterClear) {
        if ($taskPriorState.stage -ne 'initialize-mbr' -or $taskPriorState.targetSerial -ne '0169321297915182619' -or $taskPriorState.error -notlike '*already been initialized*') { throw 'Resume requires the recorded already-initialized result after clear.' }
    } else {
        $taskUsbPartition = Get-Partition -DriveLetter E
        if ($taskUsbPartition.DiskNumber -ne $taskDisk.Number) { throw 'E: no longer belongs to the verified USB.' }
    }
    $taskPreserved = Join-Path $PSScriptRoot '..\device-results\asr-backup-stopped-20261007\preservation.json'
    if (-not (Test-Path -LiteralPath $taskPreserved)) { throw 'Latest car ASR preservation manifest is missing.' }
    $taskDisk | Select-Object Number,FriendlyName,SerialNumber,UniqueId,BusType,Size,IsBoot,IsSystem,PartitionStyle | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'repartition-target-20261007.json') -Encoding utf8
    if (-not $ResumeAfterClear) {
        $taskStage = 'clear-partition-table'; Save-TaskState $false
        Clear-Disk -Number $taskDisk.Number -RemoveData -RemoveOEM -Confirm:$false
    }
    $taskStage = 'initialize-mbr'; Save-TaskState $false
    $taskAfterClear = Get-Disk -Number $taskDisk.Number
    if ($taskAfterClear.PartitionStyle -eq 'RAW') { Initialize-Disk -Number $taskDisk.Number -PartitionStyle MBR -Confirm:$false }
    elseif ($taskAfterClear.PartitionStyle -ne 'MBR') { throw 'Unexpected partition style after clear; refusing to continue.' }
    $taskRemainingPartitions = @(Get-Partition -DiskNumber $taskDisk.Number -ErrorAction SilentlyContinue)
    if ($taskRemainingPartitions.Count -ne 0) { throw 'Partition table is not empty after clear; USB may not have accepted the write. No partition overwritten.' }
    $taskStage = 'create-fat32-partition'; Save-TaskState $false
    $taskNewPartition = New-Partition -DiskNumber $taskDisk.Number -UseMaximumSize -DriveLetter E -MbrType FAT32
    $taskStage = 'format-fat32'; Save-TaskState $false
    Format-Volume -Partition $taskNewPartition -FileSystem FAT32 -NewFileSystemLabel AZERA -AllocationUnitSize 32768 -Force -Confirm:$false | Out-Null
    $taskStage = 'verify-filesystem'; Save-TaskState $false
    $taskVolume = Get-Volume -DriveLetter E
    $taskFinalDisk = Get-Disk -Number 2
    if ($taskVolume.FileSystem -ne 'FAT32' -or $taskFinalDisk.PartitionStyle -ne 'MBR' -or $taskFinalDisk.SerialNumber.Trim() -ne '0169321297915182619') { throw 'Final filesystem/disk identity verification failed.' }
    $taskVolume | Select-Object DriveLetter,FileSystem,FileSystemLabel,Size,SizeRemaining,HealthStatus | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'repartition-volume-20261007.json') -Encoding utf8
    $taskStage = 'complete'; Save-TaskState $true
} catch {
    Save-TaskState $false $_.Exception.Message
    exit 1
}
