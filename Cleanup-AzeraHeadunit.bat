@echo off
setlocal
rem Standalone cleanup tool. Embedded PowerShell provides safe literal-path removal.
rem No separate PS1 file is required. Factory/source/package/evidence files stay protected.
set "GM_CLEANUP_BATCH_FILE=%~f0"
set "GM_CLEANUP_APPLY=0"
set "GM_CLEANUP_DEPENDENCIES=0"
set "GM_CLEANUP_WHATIF=0"
set "GM_CLEANUP_INTERACTIVE=0"
if "%~1"=="" set "GM_CLEANUP_INTERACTIVE=1"
:parse
if "%~1"=="" goto run
if /i "%~1"=="/apply" goto apply
if /i "%~1"=="/dependencies" goto dependencies
if /i "%~1"=="/whatif" goto whatif
if /i "%~1"=="/nopause" goto nopause
if /i "%~1"=="/help" goto help
echo Unknown option. Use /help for supported options.
exit /b 2
:apply
set "GM_CLEANUP_APPLY=1"
shift
goto parse
:dependencies
set "GM_CLEANUP_DEPENDENCIES=1"
shift
goto parse
:whatif
set "GM_CLEANUP_WHATIF=1"
shift
goto parse
:nopause
set "GM_CLEANUP_INTERACTIVE=0"
shift
goto parse
:help
echo Cleanup-AzeraHeadunit.bat                 Preview caches, then offer deletion.
echo Cleanup-AzeraHeadunit.bat /nopause        Preview only; no prompt.
echo Cleanup-AzeraHeadunit.bat /apply          Delete listed caches and build files.
echo Cleanup-AzeraHeadunit.bat /dependencies   Preview optional toolchain/npm removal.
echo Cleanup-AzeraHeadunit.bat /apply /dependencies  Delete caches and optional dependencies.
echo Cleanup-AzeraHeadunit.bat /apply /whatif   Show deletion operations without applying.
echo Dependencies must be downloaded again for subsequent builds.
exit /b 0
:run
call :execute
set "GM_CLEANUP_EXIT=%ERRORLEVEL%"
if not "%GM_CLEANUP_INTERACTIVE%"=="1" exit /b %GM_CLEANUP_EXIT%
if not "%GM_CLEANUP_EXIT%"=="0" goto finish
choice /C YN /N /M "Delete the previewed caches and build files now? [Y/N] "
if errorlevel 2 goto finish
set "GM_CLEANUP_APPLY=1"
call :execute
set "GM_CLEANUP_EXIT=%ERRORLEVEL%"
:finish
pause
exit /b %GM_CLEANUP_EXIT%
:execute
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference = 'Stop'; try { $text = [IO.File]::ReadAllText($env:GM_CLEANUP_BATCH_FILE); $marker = '# GM_EMBEDDED_POWERSHELL_BEGIN'; $at = $text.LastIndexOf($marker); if ($at -lt 0) { throw 'Cleanup payload missing' }; & ([scriptblock]::Create($text.Substring($at + $marker.Length))) -Apply:($env:GM_CLEANUP_APPLY -eq '1') -IncludeDependencies:($env:GM_CLEANUP_DEPENDENCIES -eq '1') -WhatIf:($env:GM_CLEANUP_WHATIF -eq '1'); exit 0 } catch { Write-Error $_; exit 1 }"
exit /b %ERRORLEVEL%
# GM_EMBEDDED_POWERSHELL_BEGIN
[CmdletBinding(SupportsShouldProcess = $true)]
param(
    [switch]$Apply,
    [switch]$IncludeDependencies
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$taskRoot = [IO.Path]::GetFullPath([IO.Path]::GetDirectoryName($env:GM_CLEANUP_BATCH_FILE)).TrimEnd('\', '/')
$taskRootPrefix = $taskRoot + [IO.Path]::DirectorySeparatorChar
$taskComparison = [StringComparison]::OrdinalIgnoreCase

function Assert-SafeTarget {
    param([string]$Path)
    $absolute = [IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
    if (-not $absolute.StartsWith($taskRootPrefix, $taskComparison)) {
        throw "Target is outside the workspace or is the workspace root: $absolute"
    }
    # Check the complete ancestor chain, including the workspace itself.
    $current = $absolute
    while ($current) {
        if (Test-Path -LiteralPath $current) {
            $item = Get-Item -LiteralPath $current -Force
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "Refusing a junction, symlink, or other reparse point: $current"
            }
        }
        $parent = [IO.Directory]::GetParent($current)
        if ($null -eq $parent) { break }
        $current = $parent.FullName
    }
    return $absolute
}

function Get-TargetInventory {
    param([string]$Path)
    $absolute = Assert-SafeTarget $Path
    $item = Get-Item -LiteralPath $absolute -Force
    [long]$bytes = 0
    [long]$files = 0
    $pending = New-Object 'System.Collections.Generic.Stack[string]'
    if ($item.PSIsContainer) { $pending.Push($absolute) }
    else { $bytes = $item.Length; $files = 1 }
    while ($pending.Count) {
        $directory = $pending.Pop()
        foreach ($child in Get-ChildItem -LiteralPath $directory -Force) {
            if ($child.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "Refusing a target containing a reparse point: $($child.FullName)"
            }
            if ($child.PSIsContainer) { $pending.Push($child.FullName) }
            else { $bytes += $child.Length; $files++ }
        }
    }
    [pscustomobject]@{ Path = $absolute; Bytes = $bytes; Files = $files }
}

function Get-WorkspaceBuildProcesses {
    $names = @('cerf.exe', 'zig.exe', 'ninja.exe', 'cmake.exe', 'platformio.exe',
        'pio.exe', 'node.exe', 'python.exe', 'pythonw.exe', 'java.exe', 'javac.exe', 'MSBuild.exe')
    # A failed process query refuses deletion; it never silently assumes idle.
    @(Get-CimInstance Win32_Process -ErrorAction Stop | Where-Object {
        $_.ProcessId -ne $PID -and $names -contains $_.Name -and (
            ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($taskRootPrefix, $taskComparison)) -or
            ($_.CommandLine -and $_.CommandLine.IndexOf($taskRoot, $taskComparison) -ge 0)
        )
    })
}

# Explicit allowlist. No generic age, extension, or "unused file" heuristics.
$specifications = @(
    @{ Relative = 'phone-bridge\.platformio\.cache'; Reason = 'PlatformIO download cache' },
    @{ Relative = 'analysis\emulator-tools\vcpkg\downloads'; Reason = 'vcpkg downloads and extracted download cache' },
    @{ Relative = 'analysis\emulator-tools\vcpkg\buildtrees'; Reason = 'vcpkg intermediate builds' },
    @{ Relative = 'phone-bridge\firmware\.pio\build'; Reason = 'Phone bridge intermediate firmware builds' },
    @{ Relative = 'usb-sky-menu\source-replacement\build'; Reason = 'Standalone candidate intermediate builds and disposable emulator hosts' },
    @{ Relative = 'usb-sky-menu\source-local\build'; Reason = 'G Market v2 intermediate builds' }
)
$ghidraArchive = 'analysis\bluetooth-re\tools\ghidra_12.1.4_PUBLIC_20260921.zip'
if (Test-Path -LiteralPath (Join-Path $taskRoot 'analysis\bluetooth-re\tools\ghidra_12.1.4_PUBLIC\ghidraRun.bat') -PathType Leaf) {
    $specifications += @{ Relative = $ghidraArchive; Reason = 'Downloaded archive; extracted Ghidra installation retained' }
}
if ($IncludeDependencies) {
    if (Test-Path -LiteralPath (Join-Path $taskRoot 'phone-bridge\firmware\platformio.ini') -PathType Leaf) {
        $specifications += @{ Relative = 'phone-bridge\.platformio\packages'; Reason = 'OPTIONAL installed PlatformIO toolchains; next build must reinstall' }
    }
    if (Test-Path -LiteralPath (Join-Path $taskRoot 'iphone-usb\iphone\expo\package-lock.json') -PathType Leaf) {
        $specifications += @{ Relative = 'iphone-usb\iphone\expo\node_modules'; Reason = 'OPTIONAL installed npm dependencies; restore with npm ci' }
    }
}

$plan = @()
$skipped = @()
foreach ($specification in $specifications) {
    $target = Join-Path $taskRoot $specification.Relative
    if (-not (Test-Path -LiteralPath $target)) { continue }
    try {
        $inventory = Get-TargetInventory $target
        $plan += [pscustomobject]@{
            Relative = $specification.Relative; Path = $inventory.Path
            Bytes = $inventory.Bytes; Files = $inventory.Files; Reason = $specification.Reason
        }
    }
    catch { $skipped += "$($specification.Relative): $($_.Exception.Message)" }
}
[long]$total = 0
foreach ($entry in $plan) { $total += $entry.Bytes }
Write-Host "Workspace: $taskRoot"
Write-Host 'Protected: factory files, maps, backups, source, current packages, reports, and archived test evidence.'
if ($plan.Count) {
    $plan | Select-Object Relative, @{Name = 'GiB'; Expression = { [Math]::Round($_.Bytes / 1GB, 3) }}, Files, Reason |
        Format-Table -AutoSize -Wrap
}
Write-Host ('Reclaimable file bytes: {0:N2} GiB ({1} targets). Actual disk allocation can differ.' -f ($total / 1GB), $plan.Count)
foreach ($message in $skipped) { Write-Warning $message }
if (-not $Apply) {
    Write-Host 'PREVIEW ONLY: nothing deleted. Run this BAT with /apply to delete the listed targets.'
    Write-Host 'Use /dependencies to preview optional removal of reinstallable toolchains and npm packages.'
    return
}
if (-not $plan.Count) { Write-Host 'Nothing to remove.'; return }

$active = @(Get-WorkspaceBuildProcesses)
if ($active.Count) {
    $active | Select-Object Name, ProcessId, ExecutablePath | Format-Table -AutoSize
    throw 'Workspace build/emulator processes are active. Stop them and rerun cleanup.'
}

# Logs are tiny and stay outside the removal allowlist.
$logDirectory = Join-Path $taskRoot 'work\cleanup-logs'
[void](Assert-SafeTarget $logDirectory)
if (-not (Test-Path -LiteralPath $logDirectory)) {
    [void](New-Item -ItemType Directory -Path $logDirectory)
}
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-ffff'
$plan | Export-Csv -LiteralPath (Join-Path $logDirectory "$stamp-plan.csv") -NoTypeInformation -Encoding UTF8
$results = @()
foreach ($entry in $plan) {
    try {
        # Recheck the entire tree immediately before native PowerShell removal.
        $inventory = Get-TargetInventory $entry.Path
        if ($inventory.Bytes -ne $entry.Bytes -or $inventory.Files -ne $entry.Files) {
            throw 'Target changed after preview; refusing this target. Rerun for a fresh plan.'
        }
        if (@(Get-WorkspaceBuildProcesses).Count) { throw 'A workspace build/emulator started; refusing deletion.' }
        if ($PSCmdlet.ShouldProcess($inventory.Path, 'Permanently delete regenerable cache/build target')) {
            Remove-Item -LiteralPath $inventory.Path -Recurse -Force -ErrorAction Stop
            if (Test-Path -LiteralPath $inventory.Path) { throw 'Target remains after removal.' }
            $results += [pscustomobject]@{ Relative = $entry.Relative; Bytes = $entry.Bytes; Status = 'Deleted'; Error = '' }
            Write-Host "Removed: $($entry.Relative)"
        }
        else { $results += [pscustomobject]@{ Relative = $entry.Relative; Bytes = 0; Status = 'Not applied'; Error = '' } }
    }
    catch {
        $results += [pscustomobject]@{ Relative = $entry.Relative; Bytes = 0; Status = 'Failed or refused'; Error = $_.Exception.Message }
        Write-Warning "$($entry.Relative): $($_.Exception.Message)"
        # Partial removals and concurrent activity require a fresh manual run.
        break
    }
}
$results | Export-Csv -LiteralPath (Join-Path $logDirectory "$stamp-results.csv") -NoTypeInformation -Encoding UTF8
[long]$removed = 0
foreach ($result in $results) { if ($result.Status -eq 'Deleted') { $removed += $result.Bytes } }
Write-Host ('Verified removal: {0:N2} GiB of file bytes. Logs: {1}' -f ($removed / 1GB), $logDirectory)
