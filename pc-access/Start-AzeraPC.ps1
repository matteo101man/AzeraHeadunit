param([Parameter(Mandatory=$true)][string]$ListenAddress,[int]$Port=38941,[string]$KeyFile=(Join-Path $env:LOCALAPPDATA 'AzeraPC\pairing\pc-maintenance.key'))
$ErrorActionPreference='Stop'
if(-not(Test-Path -LiteralPath $KeyFile -PathType Leaf)){throw 'Create a pairing profile with Initialize-AzeraPC.ps1 first.'}
& python (Join-Path $PSScriptRoot 'desktop.py') --key-file $KeyFile --listen $ListenAddress --port $Port
exit $LASTEXITCODE
