param([ValidatePattern('^[0-9A-Fa-f]{4}$')][string]$ObservedPID)
# Reads PC PnP information and writes only the lab PID file; never installs a driver.
if (-not $ObservedPID) {
    $phonePids = @(Get-PnpDevice -PresentOnly | Where-Object {
        $_.InstanceId -match '^USB\\VID_05AC&PID_(12[9A][0-9A-F])\\'
    } | ForEach-Object {
        ([regex]::Match($_.InstanceId, 'PID_([0-9A-F]{4})')).Groups[1].Value
    } | Sort-Object -Unique)
    if ($phonePids.Count -ne 1) { throw 'Connect and unlock the phone with the existing cable. Need exactly one Apple PID in 1290–12AF, or explicitly supply -ObservedPID from a verified inventory.' }
    $ObservedPID = $phonePids[0]
}
$phonePidValue = [Convert]::ToInt32($ObservedPID,16)
if ($phonePidValue -lt 0x1290 -or $phonePidValue -gt 0x12AF) { throw 'This lab build supports observed phone PIDs 1290–12AF only.' }
$phonePidPath = Join-Path $PSScriptRoot '../dist/AzeraIPhone.pid'
[System.IO.File]::WriteAllText([System.IO.Path]::GetFullPath($phonePidPath),$ObservedPID.ToUpperInvariant(),[System.Text.Encoding]::ASCII)
Write-Output "Prepared AzeraIPhone.pid for Apple PID $ObservedPID. Copy it with the CE binaries. No driver was installed."
