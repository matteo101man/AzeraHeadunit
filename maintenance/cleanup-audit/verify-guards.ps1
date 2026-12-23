# Read-only guard checks against an existing candidate. Never invokes deletion.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$workspace = 'C:\Users\Matteo\Desktop\AzeraHeadunit'
$manifest = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'manifest.json') -Raw | ConvertFrom-Json
$tokens = $null; $parseErrors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile((Join-Path $PSScriptRoot 'Cleanup-Generated.ps1'),[ref]$tokens,[ref]$parseErrors)
if ($parseErrors.Count) { throw 'Helper parse error' }
foreach ($definition in $ast.FindAll({param($node) $node -is [Management.Automation.Language.FunctionDefinitionAst]},$true)) {
    Invoke-Expression $definition.Extent.Text
}
function Expect-Rejection([string]$Label, [scriptblock]$Action) {
    $rejected = $false
    try { $null = & $Action } catch { $rejected = $true }
    if (-not $rejected) { throw "Guard failed: $Label" }
    Write-Output "PASS $Label"
}
Expect-Rejection 'workspace root rejected' { Assert-SafePath $workspace }
Expect-Rejection 'D generated root rejected' { Assert-SafePath 'D:\AzeraEmulators' }
Expect-Rejection 'Xcode archive outside allow-list rejected' { Assert-SafePath 'D:\AzeraEmulators\ios-tools\Xcode_27.1.xip' }
Expect-Rejection 'iOS research outside allow-list rejected' { Assert-SafePath 'D:\iOS-research' }
$target = @($manifest.targets | Where-Object { $_.category -eq 'Python bytecode' })[0]
$null = @(Assert-Unchanged $target)
Write-Output 'PASS unchanged candidate accepted'
$changed = $target.PSObject.Copy()
$changed.entries = @($target.entries | ForEach-Object { $_.PSObject.Copy() })
$changed.entries[0].lastWriteTicks = '0'
Expect-Rejection 'changed modification time rejected' { Assert-Unchanged $changed }
$changed.entries = @()
Expect-Rejection 'changed entry set rejected' { Assert-Unchanged $changed }
$mockProcess = [pscustomobject]@{ProcessId=-123;Name='fixture.exe';CommandLine=$target.path;ExecutablePath=''}
Expect-Rejection 'process referencing target rejected' { Assert-NotInUse $target @($mockProcess) }
$mockProcess = [pscustomobject]@{ProcessId=-123;Name='MSBuild.exe';CommandLine='';ExecutablePath=''}
Expect-Rejection 'active compiler rejected' { Assert-NotInUse $target @($mockProcess) }
$locked = [IO.File]::Open($target.path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::None)
try {
    Expect-Rejection 'in-use file cannot acquire cleanup handle' {
        $unexpected = [IO.File]::Open($target.path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Delete)
        $unexpected.Dispose()
    }
} finally { $locked.Dispose() }
Write-Output 'PASS all guard checks; no deletion invoked'
