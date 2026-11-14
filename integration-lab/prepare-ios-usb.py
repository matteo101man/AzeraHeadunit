"""Derive a USB-enabled launcher; preserve original iOS research launchers."""
from pathlib import Path
import hashlib,json,sys,time
run=Path('/mnt/d/AzeraEmulators/ios-launch')/str(time.time_ns());run.mkdir(parents=True)
socket=Path('/tmp')/('azera-vusb-'+run.name+'.sock')
source=Path('/mnt/d/iOS-research/start-dozen-test.sh');text=source.read_text()
emulator=None
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
if '--coordinated' in sys.argv:
    emulator=json.loads(Path('/mnt/d/AzeraEmulators/ios-qemu-build.json').read_text())
    exe=Path(emulator['executable']).resolve()
    assert emulator['built'] and exe.is_relative_to('/opt/vphone/azera-qemu') and sha(exe)==emulator['executableSHA256']
    assert sha(Path(emulator['originalSource']))==emulator['originalSourceSHA256']
    assert sha(Path(emulator['patchedSource']))==emulator['patchedSourceSHA256']
    needle='export QEMU=/opt/vphone/mesa-dozen/qemu-system-aarch64-diag'
    assert text.count(needle)==1;text=text.replace(needle,'export QEMU='+str(exe))
needle='>> /opt/vphone/logs/iphone-dozen-shadow.log 2>&1'
assert text.count(needle)==1
text=text.replace(needle,f'-chardev socket,id=azera-vusb,path={socket},server=on,wait=off -global vresearch-vusb.chardev=azera-vusb '+needle)
(run/'rtx.sh').write_text(text)
base=Path('/mnt/d/iOS-research/memory-v2/start-limited.sh');limited=base.read_text()
needle='exec bash /mnt/d/iOS-research/start-dozen-test.sh'
assert limited.count(needle)==1
limited=limited.replace(needle,'exec bash '+str(run/'rtx.sh'))
(run/'limited.sh').write_text(limited)
report={'created':time.time(),'socket':str(socket),'qmp':'/opt/vphone/work/devices/iphone16-dozen-shadow-test/control.qmp',
        'sources':{str(p):sha(p) for p in (source,base)},'derived':{str(p):sha(p) for p in (run/'rtx.sh',run/'limited.sh')},
        'physicalUSBTested':False,'originalLaunchersModified':False,'privateEmulator':emulator}
(run/'launch.json').write_text(json.dumps(report,indent=2)+'\n')
Path('/mnt/d/AzeraEmulators/ios-usb-session.json').write_text(json.dumps(report,indent=2)+'\n')
print(run/'limited.sh')
