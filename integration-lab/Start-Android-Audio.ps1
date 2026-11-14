# Full AOSP audio fixture, independent of the existing low-memory ATD/BLE test.
$ErrorActionPreference='Stop'
$env:ANDROID_HOME='D:\AzeraEmulators\sdk'
$env:ANDROID_USER_HOME='D:\AzeraEmulators\user'
$env:ANDROID_AVD_HOME='D:\AzeraEmulators\avd'
$taskAudioRunning=Get-CimInstance Win32_Process | Where-Object { $_.Name -match '^(emulator|qemu-system-x86_64(-headless)?)\.exe$' -and $_.CommandLine -match '-avd\s+AzeraPhoneAudio' }
if($taskAudioRunning){$taskAudioRunning | Select-Object ProcessId,Name;return}
if((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory -lt 8388608){throw 'Need 8 GiB free host RAM for the full Android audio test'}
$taskAudioMeta=Get-Content -LiteralPath 'D:\AzeraEmulators\audio-image-validation.json' -Raw | ConvertFrom-Json
if(!$taskAudioMeta.prepared -or $taskAudioMeta.avd -ne 'AzeraPhoneAudio'){throw 'Prepare the full audio image first'}
$taskAudioLogs=Join-Path 'D:\AzeraEmulators\runs' (Get-Date -Format 'yyyyMMdd-HHmmss-audio')
New-Item -ItemType Directory -Path $taskAudioLogs | Out-Null
$taskAudioExecutable='D:\AzeraEmulators\sdk\emulator\emulator.exe'
$taskAudioProcess=Start-Process -FilePath $taskAudioExecutable -ArgumentList @('-avd','AzeraPhoneAudio','-no-window','-no-snapshot','-gpu','swiftshader','-port','5558') -WindowStyle Hidden -RedirectStandardOutput (Join-Path $taskAudioLogs 'stdout.log') -RedirectStandardError (Join-Path $taskAudioLogs 'stderr.log') -PassThru
@{pid=$taskAudioProcess.Id;serial='emulator-5558';logs=$taskAudioLogs;ramMiB=2048;cores=2;syntheticMicrophoneEnabled=$true;hostMicrophoneAllowed=$false;executable=$taskAudioExecutable;image=$taskAudioMeta.image} | ConvertTo-Json | Set-Content -LiteralPath 'D:\AzeraEmulators\android-audio-session.json' -Encoding UTF8
Get-Content -LiteralPath 'D:\AzeraEmulators\android-audio-session.json'
