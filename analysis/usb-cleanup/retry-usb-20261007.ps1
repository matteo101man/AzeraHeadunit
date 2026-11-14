$ErrorActionPreference = 'Stop'
$taskStage = 'identify-retry'
$taskNumber = $null
$taskResultPath = Join-Path $PSScriptRoot 'repartition-result-20261007.json'
function Save-TaskState([bool]$passed, [string]$errorText = '') {
    @{ passed=$passed; stage=$taskStage; error=$errorText; utc=[DateTime]::UtcNow.ToString('o'); targetNumber=$taskNumber; targetSerial='0169321297915182619' } | ConvertTo-Json | Set-Content -LiteralPath $taskResultPath -Encoding utf8
}
try {
    $taskMatches = @(Get-Disk | Where-Object { $_.BusType -eq 'USB' -and $_.SerialNumber.Trim() -eq '0169321297915182619' })
    if ($taskMatches.Count -ne 1) { throw 'Expected exactly one matching USB.' }
    $taskDisk = $taskMatches[0]; $taskNumber = $taskDisk.Number
    if ($taskDisk.Size -ne 31457280000 -or $taskDisk.IsBoot -or $taskDisk.IsSystem -or $taskDisk.IsReadOnly -or $taskDisk.PartitionStyle -ne 'MBR') { throw 'Disk identity, capacity, or state failed safety checks.' }
    Save-TaskState $false
    $taskPartitions = @(Get-Partition -DiskNumber $taskNumber -ErrorAction SilentlyContinue)
    if ($taskPartitions.Count -ne 0) { throw 'Unexpected existing partitions; refusing to overwrite.' }
    if (Get-Volume -DriveLetter E -ErrorAction SilentlyContinue) { throw 'E: is already occupied.' }
    if (-not (Test-Path -LiteralPath (Join-Path $PSScriptRoot '../device-results/asr-backup-stopped-20261007/preservation.json'))) { throw 'Preserved car-data manifest missing.' }
    $taskStage = 'create-fat32-partition-retry'; Save-TaskState $false
    $taskPartition = New-Partition -DiskNumber $taskNumber -UseMaximumSize -DriveLetter E -MbrType FAT32
    $taskCheck = Get-Disk -Number $taskPartition.DiskNumber
    if ($taskCheck.SerialNumber.Trim() -ne '0169321297915182619' -or $taskCheck.BusType -ne 'USB' -or $taskCheck.IsBoot -or $taskCheck.IsSystem) { throw 'Identity changed before format.' }
    $taskStage = 'format-fat32-retry'; Save-TaskState $false
    Format-Volume -Partition $taskPartition -FileSystem FAT32 -NewFileSystemLabel AZERA -AllocationUnitSize 32768 -Force -Confirm:$false | Out-Null
    $taskStage = 'verify-filesystem'; Save-TaskState $false
    $taskVolume = Get-Volume -DriveLetter E
    $taskFinalPartition = Get-Partition -DriveLetter E
    $taskFinalDisk = Get-Disk -Number $taskFinalPartition.DiskNumber
    if ($taskVolume.FileSystem -ne 'FAT32' -or $taskFinalDisk.SerialNumber.Trim() -ne '0169321297915182619' -or $taskFinalDisk.Size -ne 31457280000) { throw 'Final volume verification failed.' }
    $taskVolume | Select-Object DriveLetter,FileSystem,FileSystemLabel,Size,SizeRemaining,HealthStatus | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'repartition-volume-20261007.json') -Encoding utf8
    $taskStage = 'complete'; Save-TaskState $true
} catch { Save-TaskState $false $_.Exception.Message; exit 1 }
