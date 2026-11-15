# Smaller isolated lab profile; reuse the existing cgroup and Windows RAM guard.
param([switch]$Usb,[switch]$Coordinated,[ValidateSet('2G','3G')][string]$GuestMemory='3G')
$ErrorActionPreference='Stop'
$mutex=New-Object System.Threading.Mutex($false,'Local\VPhoneLabResearchSession')
$owned=$false
try {
 try{$owned=$mutex.WaitOne(0)}catch [System.Threading.AbandonedMutexException]{$owned=$true}
 if(-not $owned){throw 'The existing iPhone research launcher owns the session.'}
 & wsl.exe -d VPhoneLab --exec pgrep -x qemu-system-aar >$null 2>&1
 if($LASTEXITCODE -eq 0){throw 'An iPhone VM is already running; follow that process.'}
 if($LASTEXITCODE -ne 1){throw 'Unable to check the existing VM state.'}
 $free=(Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory
 if($free -lt 10485760){throw 'Need 10 GiB of free host RAM before trying the smaller iPhone profile.'}
 if($Coordinated -and -not $Usb){throw '-Coordinated requires -Usb.'}
 $launchArgs=@('-d','VPhoneLab','--exec','env',"AZERA_IOS_MEMORY=$GuestMemory",'bash','/mnt/c/Users/Matteo/Desktop/AzeraHeadunit/integration-lab/ios-small.sh')
 if($Usb){$launchArgs+='--usb'}
 if($Coordinated){$launchArgs+='--coordinated'}
 $job=Start-Process -FilePath "$env:WINDIR\System32\wsl.exe" -ArgumentList $launchArgs -WindowStyle Hidden -PassThru
 @{hostPid=$job.Id;created=[DateTimeOffset]::UtcNow.ToUnixTimeSeconds();guestMemory=$GuestMemory;translationCacheMiB=256;profile='RTX shadow VM';guard='D:\iOS-research\memory-v2\guard.ps1';virtualUSB=$Usb.IsPresent;coordinatedUSB=$Coordinated.IsPresent;physicalPhoneTested=$false} | ConvertTo-Json | Set-Content -LiteralPath 'D:\AzeraEmulators\ios-session.json' -Encoding UTF8
 & 'D:\iOS-research\memory-v2\guard.ps1' -HostPid $job.Id
}finally{if($owned){$mutex.ReleaseMutex()};$mutex.Dispose()}
