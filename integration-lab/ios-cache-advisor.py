"""Reclaim only clean cache of this VM's two disk-image layers, never guest RAM.

The guest lives on btrfs-in-a-file. QEMU IO can populate both inner and outer
Linux file caches, which the Windows free-memory guard sees as VM pressure.
POSIX_FADV_DONTNEED is best effort: dirty/mapped pages remain owned by Linux.
No sync, global drop_caches, guest writes, account access or guard changes.
"""
from pathlib import Path
import json,os,time
VM='/opt/vphone/work/devices/iphone16-dozen-shadow-test'
DISKS=(Path(VM)/'Disk.img',Path('/opt/vphone/work.btrfs'))
OUT=Path('/mnt/d/AzeraEmulators/ios-cache')/str(time.time_ns())
OUT.mkdir(parents=True,exist_ok=True)
allowed={b'/opt/vphone/mesa-dozen/qemu-system-aarch64-diag'}
build=Path('/mnt/d/AzeraEmulators/ios-qemu-build.json')
if build.is_file():
    metadata=json.loads(build.read_text());exe=Path(metadata['executable']).resolve()
    assert metadata['built'] and exe.is_relative_to('/opt/vphone/azera-qemu')
    allowed.add(str(exe).encode())
def candidates():
    for p in Path('/proc').iterdir():
        if not p.name.isdigit():continue
        try:args=(p/'cmdline').read_bytes().split(b'\0')
        except (FileNotFoundError,ProcessLookupError,PermissionError):continue
        if args and args[0] in allowed and any(VM.encode() in a for a in args):yield p
deadline=time.monotonic()+60
while True:
    found=list(candidates())
    if len(found)==1:process=found[0];break
    if len(found)>1:raise RuntimeError('Ambiguous VM ownership')
    if time.monotonic()>deadline:raise TimeoutError('Task VM did not launch')
    time.sleep(.5)
identity=(process/'stat').read_text().split()[21]
with (OUT/'samples.jsonl').open('a',buffering=1) as log:
    while True:
        try:
            if (process/'stat').read_text().split()[21]!=identity:break
            status=(process/'status').read_text()
        except (FileNotFoundError,ProcessLookupError):break
        sample={'time':time.time(),'pid':int(process.name),'startTicks':identity,'advised':[]}
        for path in DISKS:
            try:
                fd=os.open(path,os.O_RDONLY)
                try:os.posix_fadvise(fd,0,0,os.POSIX_FADV_DONTNEED)
                finally:os.close(fd)
                sample['advised'].append(str(path))
            except OSError as error:sample.setdefault('errors',[]).append(str(error))
        sample['linuxMemory']={line.split(':')[0]:line.split(':')[1].strip() for line in Path('/proc/meminfo').read_text().splitlines() if line.startswith(('MemAvailable:','MemFree:','Cached:','Shmem:'))}
        sample['qemuMemory']={line.split(':')[0]:line.split(':')[1].strip() for line in status.splitlines() if line.startswith(('VmRSS:','RssAnon:','RssFile:','RssShmem:'))}
        log.write(json.dumps(sample)+'\n')
        time.sleep(10)
