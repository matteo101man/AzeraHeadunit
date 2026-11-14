param([switch]$RegisterDevice)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$taskNode = Join-Path $env:USERPROFILE '.cache\codex-runtimes\codex-primary-runtime\dependencies\node\bin\node.exe'
if (!(Test-Path -LiteralPath $taskNode)) { $taskNode = (Get-Command node).Source }
$env:PATH = (Split-Path -Parent $taskNode) + ';' + $env:PATH
$env:EAS_NO_VCS = '1'
$taskEas = Get-ChildItem -LiteralPath (Join-Path $env:LOCALAPPDATA 'npm-cache\_npx') -Directory -ErrorAction SilentlyContinue | ForEach-Object {
  $taskPackage = Join-Path $_.FullName 'node_modules\eas-cli\package.json'
  if (Test-Path -LiteralPath $taskPackage) {
    if ((Get-Content -LiteralPath $taskPackage -Raw | ConvertFrom-Json).version -eq '24.12.0') { Join-Path $_.FullName 'node_modules\eas-cli\bin\run' }
  }
} | Select-Object -First 1
if (!$taskEas) { throw 'Run npx --yes eas-cli@24.12.0 whoami once, then run this script again.' }
if ($RegisterDevice) { & $taskNode $taskEas device:create; exit $LASTEXITCODE }
& $taskNode $taskEas build --platform ios --profile preview
exit $LASTEXITCODE
