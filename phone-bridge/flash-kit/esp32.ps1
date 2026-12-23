# ESP32-S3 (Hosyond N16R8) flash kit for the G Market Wi-Fi bridge.
# Used by the .cmd files next to it:  backup | flash | restore | monitor | info
# Plug the board into this PC with its UART / COM USB-C port (not the "USB" / native one).
param([Parameter(Mandatory=$true)][ValidateSet('backup','flash','restore','monitor','info')][string]$Action)
$ErrorActionPreference = 'Stop'
$Kit     = Split-Path -Parent $MyInvocation.MyCommand.Path
$Bridge  = Split-Path -Parent $Kit
$Py      = Join-Path $Bridge '.venv\Scripts\python.exe'
$Esptool = Join-Path $Bridge '.platformio\packages\tool-esptoolpy\esptool.py'
$Images  = Join-Path $Kit 'images'
$Backups = 'D:\AzeraTools\esp32-backups'
New-Item -ItemType Directory -Force $Backups | Out-Null

function Say($t, $c = 'White') { Write-Host $t -ForegroundColor $c }
function Fail($t) { Say "`nSTOPPED: $t" Red; exit 1 }

function Pick-Port {
  # USB serial ports only (this PC also has a built-in COM1, which is never the board)
  $ports = @(Get-CimInstance Win32_PnPEntity -ErrorAction SilentlyContinue | Where-Object { $_.PNPDeviceID -like 'USB*' -and $_.Name -match '\((COM\d+)\)' } |
             ForEach-Object { if ($_.Name -match '\((COM\d+)\)') { $Matches[1] } } | Sort-Object -Unique)
  if (-not $ports) { Fail 'No COM port found. Plug the board into its UART USB-C port (and check the cable carries data).' }
  if ($ports.Count -eq 1) { Say "Board port: $ports" Cyan; return $ports }
  Say "Several COM ports: $($ports -join ', ')" Yellow
  $p = Read-Host 'Type the board port (e.g. COM5). Unplug/replug the board and watch which one appears if unsure'
  if ($ports -notcontains $p) { Fail "$p is not one of $($ports -join ', ')" }
  return $p
}
function Esp([string[]]$a) {
  & $Py $Esptool @a
  if ($LASTEXITCODE -ne 0) { Fail "esptool $($a[4..($a.Count-1)] -join ' ') failed (exit $LASTEXITCODE). If it can't connect: hold BOOT, tap RESET (RST/EN), release BOOT, then run again." }
}
function Board-Info($port) {
  $out = & $Py $Esptool --chip esp32s3 --port $port --baud 115200 flash_id 2>&1 | Out-String
  if ($LASTEXITCODE -ne 0) { Write-Host $out; Fail 'Could not talk to the board (see above). Hold BOOT, tap RESET, release BOOT, try again.' }
  $mac  = if ($out -match 'MAC:\s*([0-9a-f:]{17})') { $Matches[1] -replace ':','' } else { Fail 'No MAC address in the reply.' }
  $size = if ($out -match 'Detected flash size:\s*(\d+)MB') { [int]$Matches[1] } else { Fail 'Flash size not detected.' }
  [pscustomobject]@{ Mac = $mac; SizeMB = $size; Text = $out }
}
function Latest-Backup($mac) {
  Get-ChildItem $Backups -Filter "esp32-$mac-*.bin" -ErrorAction SilentlyContinue |
    Where-Object { Test-Path ($_.FullName + '.verified') } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
}

switch ($Action) {
  'info' { $p = Pick-Port; $i = Board-Info $p; Write-Host $i.Text; $b = Latest-Backup $i.Mac
           if ($b) { Say "Verified backup for this board: $($b.FullName)" Green } else { Say 'No verified backup of this board yet: run 1-backup-esp32.cmd first.' Yellow } }

  'backup' {
    $p = Pick-Port; $i = Board-Info $p
    Say "Board $($i.Mac), $($i.SizeMB) MB flash. Reading the WHOLE chip (about 3-6 minutes)..." Cyan
    $file = Join-Path $Backups ("esp32-{0}-{1}MB-{2}.bin" -f $i.Mac, $i.SizeMB, (Get-Date -Format 'yyyyMMdd-HHmmss'))
    Esp @('--chip','esp32s3','--port',$p,'--baud','921600','read_flash','0',('0x{0:X}' -f ($i.SizeMB*1MB)),$file)
    if ((Get-Item $file).Length -ne $i.SizeMB*1MB) { Fail 'Backup file has the wrong size.' }
    Say 'Checking the backup against the chip (the chip computes its own checksum)...' Cyan
    Esp @('--chip','esp32s3','--port',$p,'--baud','921600','verify_flash','0x0',$file)
    $hash = (Get-FileHash $file -Algorithm SHA256).Hash
    Set-Content ($file + '.verified') "verified $(Get-Date -Format s) sha256 $hash" -Encoding ASCII
    Say "`nBACKUP OK: $file`nKeep this file: 3-restore-esp32.cmd puts it back exactly." Green }

  'flash' {
    foreach ($f in 'bootloader.bin','partitions.bin','firmware.bin') { if (-not (Test-Path (Join-Path $Images $f))) { Fail "images\$f is missing (the firmware wasn't staged)." } }
    $p = Pick-Port; $i = Board-Info $p
    $b = Latest-Backup $i.Mac
    if (-not $b) { Fail "No verified backup of board $($i.Mac). Run 1-backup-esp32.cmd first - the flash won't run without one." }
    Say "Backup on file: $($b.Name)" Green
    Say 'Writing the G Market Wi-Fi bridge firmware...' Cyan
    Esp @('--chip','esp32s3','--port',$p,'--baud','921600','write_flash','--flash_mode','dio','--flash_freq','80m','--flash_size','keep',
          '0x0',(Join-Path $Images 'bootloader.bin'),'0x8000',(Join-Path $Images 'partitions.bin'),'0x10000',(Join-Path $Images 'firmware.bin'))
    Esp @('--chip','esp32s3','--port',$p,'--baud','921600','verify_flash','--flash_mode','dio','--flash_freq','80m','--flash_size','keep',
          '0x0',(Join-Path $Images 'bootloader.bin'),'0x8000',(Join-Path $Images 'partitions.bin'),'0x10000',(Join-Path $Images 'firmware.bin'))
    Say "`nFLASHED AND VERIFIED. Next: run 4-monitor-esp32.cmd to watch it start (it shows the Bluetooth pairing PIN)." Green }

  'restore' {
    $p = Pick-Port; $i = Board-Info $p
    $b = Latest-Backup $i.Mac
    if (-not $b) { Fail "No verified backup for board $($i.Mac) in $Backups." }
    $ans = Read-Host "Write $($b.Name) back to the board (replaces what is on it now)? Type YES"
    if ($ans -ne 'YES') { Fail 'Cancelled.' }
    Esp @('--chip','esp32s3','--port',$p,'--baud','921600','write_flash','--flash_size','keep','0x0',$b.FullName)
    Esp @('--chip','esp32s3','--port',$p,'--baud','921600','verify_flash','0x0',$b.FullName)
    Say "`nRESTORED the original firmware ($($b.Name))." Green }

  'monitor' {
    $p = Pick-Port
    Say "Serial log on $p at 115200 baud. Press RESET on the board to see it from the start. Ctrl+C to quit." Cyan
    & $Py -m platformio device monitor --port $p --baud 115200 }
}
