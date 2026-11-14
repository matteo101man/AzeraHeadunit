"""Reuse the installed test host, serializing runners without cloning a ROM.
The lock covers cooperating runners. Also refuse any already-running CERF.
"""
import atexit,hashlib,msvcrt,shutil,subprocess,sys
from pathlib import Path
_lease=None
def prepare(boot,name):
 global _lease
 if sys.argv[1:] not in ([],['--isolated-host']):
  raise ValueError('Only optional --isolated-host is supported')
 root=Path(__file__).resolve().parent
 lease=root/'build/native-host.lock';lease.parent.mkdir(parents=True,exist_ok=True)
 _lease=lease.open('a+b')
 if lease.stat().st_size==0:_lease.write(b'0');_lease.flush()
 _lease.seek(0)
 try:msvcrt.locking(_lease.fileno(),msvcrt.LK_NBLCK,1)
 except OSError:
  _lease.close();_lease=None;raise RuntimeError('Another replacement native runner holds the host lease')
 def release():
  global _lease
  if _lease is not None:
   _lease.seek(0);msvcrt.locking(_lease.fileno(),msvcrt.LK_UNLCK,1);_lease.close();_lease=None
 atexit.register(release)
 query=subprocess.run(['powershell.exe','-NoProfile','-Command',"$ErrorActionPreference='Stop'; @(Get-CimInstance Win32_Process | Where-Object { $_.Name -eq 'cerf.exe' } | Select-Object -ExpandProperty ProcessId) | ConvertTo-Json -Compress"],capture_output=True,text=True)
 if query.returncode:raise RuntimeError('Cannot verify emulator host availability: '+query.stderr)
 if query.stdout.strip():raise RuntimeError('CERF is already running; refusing to overwrite a live test host')
 if not (boot.HOST/'cerf.exe').is_file():raise FileNotFoundError(boot.HOST/'cerf.exe')
 if sys.argv[1:]==['--isolated-host']:
  host=root/'build'/name;host.mkdir(parents=True,exist_ok=True)
  for item in ('cerf.exe','db.json'):shutil.copyfile(boot.HOST/item,host/item)
  boot.HOST=host;boot.DEVICE=host/'devices/azera-test'
 return {'reusedExistingHost':not sys.argv[1:],'helperSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'host':str(boot.HOST)}
