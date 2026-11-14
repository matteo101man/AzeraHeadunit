param([switch]$MicrophoneFixture,[switch]$PreviousAudioBackend)
$ErrorActionPreference='Stop'
$env:ANDROID_HOME='D:\AzeraEmulators\sdk'
$env:ANDROID_USER_HOME='D:\AzeraEmulators\user'
$env:ANDROID_AVD_HOME='D:\AzeraEmulators\avd'
$env:JAVA_HOME='C:\Program Files\Microsoft\jdk-21.0.12.101-hotspot'
$running=Get-CimInstance Win32_Process | Where-Object { $_.Name -match '^(emulator|qemu-system-x86_64(-headless)?)\.exe$' -and $_.CommandLine -match '-avd\s+AzeraPhone' }
if($running){$running | Select-Object ProcessId,Name;return}
if((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory -lt 8388608){throw 'Less than 8 GiB free host RAM; leave room for the emulator and host before launching.'}
if(-not(Test-Path -LiteralPath 'D:\AzeraEmulators\avd\AzeraPhone.avd\config.ini')){throw 'Run create-android-avd.py first.'}
$taskAndroidExecutable='D:\AzeraEmulators\sdk\emulator\emulator.exe'
if($PreviousAudioBackend){
    $taskAndroidBackend=Get-Content -LiteralPath 'D:\AzeraEmulators\audio-backend-15261927\validation.json' -Raw | ConvertFrom-Json
    $taskAndroidExecutable=$taskAndroidBackend.executable
    if((Get-FileHash -LiteralPath $taskAndroidExecutable -Algorithm SHA256).Hash.ToLowerInvariant() -ne $taskAndroidBackend.executableSHA256){throw 'Private audio backend hash changed'}
}
$logs=Join-Path 'D:\AzeraEmulators\runs' (Get-Date -Format 'yyyyMMdd-HHmmss')
New-Item -ItemType Directory -Force -Path $logs | Out-Null
$taskAndroidArguments=@('-avd','AzeraPhone','-no-window','-no-snapshot','-gpu','swiftshader','-port','5556')
if($MicrophoneFixture){
    $taskAndroidConfig='D:\AzeraEmulators\avd\AzeraPhone.avd\config.ini'
    $taskAndroidText=[System.IO.File]::ReadAllText($taskAndroidConfig)
    if($taskAndroidText -match '(?m)^hw\.audioInput[ \t]*=[ \t]*no[ \t]*\r?$'){
        Copy-Item -LiteralPath $taskAndroidConfig -Destination (Join-Path $logs 'config-before-microphone.ini')
        [System.IO.File]::WriteAllText($taskAndroidConfig,[regex]::Replace($taskAndroidText,'(?m)^hw\.audioInput[ \t]*=[ \t]*no[ \t]*\r?$','hw.audioInput = yes'))
    }
    if([System.IO.File]::ReadAllText($taskAndroidConfig) -notmatch '(?m)^hw\.audioInput[ \t]*=[ \t]*yes[ \t]*\r?$'){throw 'Synthetic audio test requires hw.audioInput=yes'}
    # Retain VirtioSndCard: current Android kernels provide virtio_snd, and the
    # upstream card registers input-voice callbacks for the gRPC forwarder.
    # Audio engine enabled for gRPC synthetic injection. Do NOT add
    # -allow-host-audio: real host input is disabled by the emulator's default.
}else{$taskAndroidArguments+='-no-audio'}
$process=Start-Process -FilePath $taskAndroidExecutable -ArgumentList $taskAndroidArguments -WindowStyle Hidden -RedirectStandardOutput (Join-Path $logs 'stdout.log') -RedirectStandardError (Join-Path $logs 'stderr.log') -PassThru
@{pid=$process.Id;serial='emulator-5556';logs=$logs;ramMiB=1536;cores=2;syntheticMicrophoneEnabled=[bool]$MicrophoneFixture;hostMicrophoneAllowed=$false;executable=$taskAndroidExecutable} | ConvertTo-Json | Set-Content -LiteralPath 'D:\AzeraEmulators\android-session.json' -Encoding UTF8
Get-Content -LiteralPath 'D:\AzeraEmulators\android-session.json'
