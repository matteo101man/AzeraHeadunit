# Read-only Windows USB inventory. No installs, device resets, or driver changes.
# Run with the existing iPhone cable connected to the PC, phone unlocked.
$phoneDevices = @(Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -match '^USB\\VID_05AC&PID_[0-9A-F]{4}' })
$phoneReport = @($phoneDevices | ForEach-Object {
    $phoneIdentity = [regex]::Match($_.InstanceId, 'VID_([0-9A-F]{4})&PID_([0-9A-F]{4})')
    $phoneInterface = [regex]::Match($_.InstanceId, '&MI_([0-9A-F]{2})')
    $phoneService = Get-PnpDeviceProperty -InstanceId $_.InstanceId -KeyName 'DEVPKEY_Device_Service' -ErrorAction SilentlyContinue
    [pscustomobject]@{
        VID = $phoneIdentity.Groups[1].Value
        PID = $phoneIdentity.Groups[2].Value
        Interface = $(if ($phoneInterface.Success) { $phoneInterface.Groups[1].Value } else { 'device' })
        Status = $_.Status
        Class = $_.Class
        Name = $_.FriendlyName
        Service = $phoneService.Data
    }
})
[pscustomobject]@{
    Scope = 'Read-only Windows PnP inventory; device serial and instance paths omitted'
    AppleUsbDevices = $phoneReport
    Interpretation = 'PC enumeration can confirm cable data operation and observed PID; it does not establish enumeration or communication on the Azera.'
} | ConvertTo-Json -Depth 4
