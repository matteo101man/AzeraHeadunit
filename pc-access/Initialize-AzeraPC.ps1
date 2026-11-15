param([Parameter(Mandatory=$true)][string]$PcAddress,[int]$Port=38941,[string]$PairDirectory=(Join-Path $env:LOCALAPPDATA 'AzeraPC\pairing'))
$ErrorActionPreference='Stop'
$parsed=[System.Net.IPAddress]::Parse($PcAddress)
if($parsed.AddressFamily -ne [System.Net.Sockets.AddressFamily]::InterNetwork){throw 'Use the PC IPv4 address reachable from the headunit network.'}
& python (Join-Path $PSScriptRoot 'client.py') --make-pairing $PairDirectory --pc-address $PcAddress --port $Port
if($LASTEXITCODE -ne 0){throw 'Pairing profile creation failed. Existing keys are preserved.'}
Write-Host 'Copy AzeraPC.exe and AzeraPC.pair together to a writable folder on CE. Keep the PC key private.'
