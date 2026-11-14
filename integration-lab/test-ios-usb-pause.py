"""Real iOS USB configuration survives QMP pause; DMA waits for resume."""
from pathlib import Path
import asyncio,contextlib,hashlib,importlib.util,json,struct,sys,time
HERE=Path(__file__).resolve().parent
source=Path('/opt/vphone/src/vphone-linux/tools/vusb-usbip.py')
spec=importlib.util.spec_from_file_location('vusb',source);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
sys.path.insert(0,'/opt/vphone/src/vphone-linux/tools');from qmp import Qmp
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
async def main():
    meta=json.loads(Path('/mnt/d/AzeraEmulators/ios-usb-session.json').read_text());build=meta['privateEmulator']
    assert build and sha(Path(build['executable']))==build['executableSHA256']
    q=Qmp(meta['qmp']);q.s.settimeout(8);assert q.cmd('query-status')['return']['running']
    def control(name):
        result=q.cmd(name)
        if 'error' in result:raise RuntimeError(str(result['error']))
        return result['return']
    reader,writer=await asyncio.open_unix_connection(meta['socket']);usb=module.VUSB(reader,writer);pump=asyncio.create_task(usb.run())
    report={'passed':False,'time':time.time(),'physicalUSBTested':False,'emulatorSHA256':build['executableSHA256'],
        'producerSHA256':sha(Path(__file__)),'scope':'Actual normal iOS USB controller: configuration retained, no unplug notification on pause, and queued control request completes only after resume.'}
    try:
        report['phase']='bus reset'
        await usb.reset(timeout=15)
        async def request(t,r,v,n):return await usb.control(struct.pack('<BBHHH',t,r,v,0,n))
        report['phase']='normal device descriptor'
        device=await request(0x80,6,0x100,18);assert len(device)==18 and device[8:12]==bytes.fromhex('ac05a812')
        await request(0,5,1,0);await request(0,9,1,0);assert await request(0x80,8,0,1)==b'\x01'
        assert not usb.detached.is_set()
        report['phase']='paused control transfer'
        control('stop');assert not control('query-status')['running']
        pending=asyncio.create_task(request(0x80,8,0,1))
        await asyncio.sleep(.3)
        assert not usb.detached.is_set(),'Pause signalled a false controller unplug'
        assert not pending.done(),'USB control DMA completed while guest was paused'
        report['phase']='resumed control transfer'
        control('cont');assert await asyncio.wait_for(pending,8)==b'\x01'
        assert not usb.detached.is_set()
        assert await request(0x80,6,0x100,18)==device
        report.update(passed=True,phase='complete',configurationBefore=1,configurationAfter=1,falseUnplugObserved=False,pausedDMACompleted=False)
    except Exception as error:report['error']=type(error).__name__+': '+str(error)
    finally:
        control('cont');q.f.close();q.s.close();pump.cancel()
        with contextlib.suppress(asyncio.CancelledError,asyncio.IncompleteReadError):await pump
        writer.close();await writer.wait_closed()
        folder=HERE/'ios-usb-pause-runs'/str(time.time_ns());folder.mkdir(parents=True)
        (folder/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'ios-usb-pause-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(json.dumps(report,indent=2))
    if not report['passed']:raise SystemExit(1)
asyncio.run(main())
