[CmdletBinding()]
param([ValidateSet('DryRun','Delete')][string]$Mode = 'DryRun')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$manifestPath = Join-Path $PSScriptRoot 'manifest.json'
$hashProvider = [Security.Cryptography.SHA256]::Create()
try { $manifestHash = [BitConverter]::ToString($hashProvider.ComputeHash([IO.File]::ReadAllBytes($manifestPath))).Replace('-','') }
finally { $hashProvider.Dispose() }
if ($manifestHash -ne '44FAD9E782889C4048FB2ED0FDE2F4A5F2002E194522D120C8AC47F3A12DCC46') {
    throw 'Static measured manifest changed; perform a new audit and review before resealing the helper.'
}
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
$workspace = 'C:\Users\Matteo\Desktop\AzeraHeadunit'
if ($manifest.workspace -ne $workspace -or $manifest.schema -ne 1) { throw 'Unexpected manifest/workspace' }
$review = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'dependency-review.json') -Raw | ConvertFrom-Json
function Is-Under([string]$Path, [string]$Root) {
    return $Path.StartsWith($Root.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)
}
function Assert-SafePath([string]$Path) {
    $full = [IO.Path]::GetFullPath($Path)
    if ($full -cne $Path -or $full -eq $workspace -or $full -eq 'D:\AzeraEmulators') { throw "Noncanonical/root path: $Path" }
    $allowed = $false
    foreach ($root in $manifest.allowedRoots) {
        # Manifest roots themselves must be within the intended generated-work locations.
        if (-not ((Is-Under $root "$workspace\analysis\emulator-tools") -or
                  (Is-Under $root "$workspace\analysis\prototypes\usb-startup") -or
                  $root -eq "$workspace\analysis\emulator-tools" -or
                  $root -eq "$workspace\analysis\prototypes\usb-startup" -or
                  ((Is-Under $root $workspace) -and (Split-Path $root -Leaf) -eq '__pycache__'))) {
            throw "Unapproved generated root: $root"
        }
        if (Is-Under $full $root) { $allowed = $true }
    }
    if (-not $allowed) { throw "Outside explicit generated roots: $Path" }
    $ancestor = $full
    while ($ancestor) {
        if ([IO.File]::GetAttributes($ancestor) -band [IO.FileAttributes]::ReparsePoint) { throw "Reparse point: $ancestor" }
        $ancestor = [IO.Path]::GetDirectoryName($ancestor)
    }
    if ((Resolve-Path -LiteralPath $full).ProviderPath -ne $full) { throw "Resolved path changed: $full" }
}
function Get-Snapshot([string]$Path) {
    Assert-SafePath $Path
    $pending = [Collections.Generic.Stack[IO.FileSystemInfo]]::new()
    if ([IO.Directory]::Exists($Path)) { $pending.Push([IO.DirectoryInfo]::new($Path)) }
    else { $pending.Push([IO.FileInfo]::new($Path)) }
    while ($pending.Count) {
        $item = $pending.Pop()
        $item.Refresh()
        $current = $item.FullName
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Reparse point: $current" }
        $relative = $current.Substring($Path.Length)
        $directory = [bool]($item.Attributes -band [IO.FileAttributes]::Directory)
        $length = 0L
        if (-not $directory) { $length = $item.Length }
        [pscustomobject]@{ relative=$relative; directory=$directory; bytes=$length;
            lastWriteTicks=$item.LastWriteTimeUtc.Ticks.ToString(); creationTicks=$item.CreationTimeUtc.Ticks.ToString(); attributes=[int]$item.Attributes }
        if ($directory) {
            foreach ($child in $item.GetFileSystemInfos()) { $pending.Push($child) }
        }
    }
}
function Assert-Unchanged($Target) {
    $actual = @(Get-Snapshot $Target.path)
    if ($actual.Count -ne $Target.entries.Count) { throw "File/directory count changed since audit: $($Target.path)" }
    $lookup = @{}
    foreach ($entry in $Target.entries) { $lookup[$entry.relative] = $entry }
    foreach ($entry in $actual) {
        if (-not $lookup.ContainsKey($entry.relative)) { throw "New entry: $($Target.path)$($entry.relative)" }
        $expected = $lookup[$entry.relative]
        foreach ($field in 'directory','bytes','lastWriteTicks','creationTicks','attributes') {
            if ($entry.$field -ne $expected.$field) { throw "Changed since audit ($field): $($Target.path)$($entry.relative)" }
        }
    }
    return $actual
}
function Assert-NotInUse($Target, $Processes) {
    foreach ($process in $Processes) {
        if ($process.ProcessId -eq $PID) { continue }
        if ($process.Name -match '^(MSBuild|cl|link|ninja|cmake|cerf)\.exe$' -or
            ($process.CommandLine -and $process.CommandLine.IndexOf($Target.path,[StringComparison]::OrdinalIgnoreCase) -ge 0) -or
            ($process.ExecutablePath -and (Is-Under $process.ExecutablePath $Target.path))) {
            throw "Potential active use by process $($process.ProcessId) $($process.Name): $($Target.path)"
        }
    }
}
# All tracked paths stay protected, including newly tracked evidence since the audit.
$tracked = @(& git -C $workspace -c core.quotepath=false ls-files)
if ($LASTEXITCODE -ne 0) { throw 'Cannot check Git tracked paths' }
$tracked = @($tracked | ForEach-Object { [IO.Path]::GetFullPath((Join-Path $workspace $_)) })
$trackedAncestors = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach ($path in $tracked) {
    $ancestor = $path
    while ($ancestor -and (Is-Under $ancestor $workspace)) {
        $null = $trackedAncestors.Add($ancestor)
        $ancestor = [IO.Path]::GetDirectoryName($ancestor)
    }
}
# Re-read audit reference sources plus newly created current manifests before each run.
$referenceFiles = @($review.scannedReferenceFiles)
$referenceFiles += @(Get-ChildItem -LiteralPath "$workspace\analysis\emulator-tools" -File -Filter '*.json' | Select-Object -ExpandProperty FullName)
foreach ($folder in @("$workspace\integration-lab", "$workspace\carplay-ce\build")) {
    if (Test-Path -LiteralPath $folder) {
        $referenceFiles += @(Get-ChildItem -LiteralPath $folder -Recurse -File -Filter '*.json' | Select-Object -ExpandProperty FullName)
    }
}
$references = [Collections.Generic.List[string]]::new()
foreach ($file in ($referenceFiles | Sort-Object -Unique)) {
    if (Test-Path -LiteralPath $file -PathType Leaf) { $references.Add([IO.File]::ReadAllText($file)) }
}
$total = 0L; $skipped = 0; $processed = 0
$dryProcesses = @(Get-CimInstance Win32_Process)
$runReferenceCache = @{}
Write-Output "Mode: $Mode. Static audit: $($manifest.auditedUtc)"
foreach ($target in $manifest.targets) {
    $handles = [Collections.Generic.List[IO.FileStream]]::new()
    try {
        if (-not (Test-Path -LiteralPath $target.path)) { Write-Output "MISSING $($target.path)"; continue }
        Assert-SafePath $target.path
        if ($trackedAncestors.Contains($target.path)) { throw "Target contains a Git tracked path: $($target.path)" }
        if ($target.category -in @('obsolete per-run ROM','obsolete test linker intermediates')) {
            $runName = $target.path.Substring(("$workspace\analysis\prototypes\usb-startup\").Length).Split('\')[0]
            if (-not $runReferenceCache.ContainsKey($runName)) {
                $runReferenceCache[$runName] = $false
                foreach ($text in $references) {
                    if ($text.Contains($runName)) { $runReferenceCache[$runName] = $true; break }
                }
            }
            if ($runReferenceCache[$runName]) { throw "Now referenced by source/evidence/manifest: $runName" }
        }
        $snapshot = @(Assert-Unchanged $target)
        if ($Mode -eq 'Delete') { Assert-NotInUse $target @(Get-CimInstance Win32_Process) }
        else { Assert-NotInUse $target $dryProcesses }
        # Open every file without sharing read/write access. Keep handles until after
        # removal; FileShare.Delete allows this process's literal-path deletion.
        foreach ($entry in $snapshot) {
            if (-not $entry.directory) {
                $file = $target.path + $entry.relative
                $handles.Add([IO.File]::Open($file,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Delete))
            }
        }
        $null = @(Assert-Unchanged $target)
        if ($Mode -eq 'Delete') {
            Assert-SafePath $target.path
            Assert-NotInUse $target @(Get-CimInstance Win32_Process)
            Remove-Item -LiteralPath $target.path -Recurse -Force -ErrorAction Stop
            Write-Output "DELETED $($target.bytes) bytes $($target.path)"
        } else { Write-Output "WOULD DELETE $($target.bytes) bytes $($target.path)" }
        $total += [long]$target.bytes; $processed++
    } catch {
        $skipped++; Write-Output "SKIP $($target.path): $($_.Exception.Message)"
    } finally { foreach ($handle in $handles) { $handle.Dispose() } }
}
Write-Output "RESULT mode=$Mode eligibleTargets=$processed eligibleBytes=$total skipped=$skipped"
if ($skipped) { exit 2 }
