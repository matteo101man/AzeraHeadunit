"""Enumerate the running normal-OS VM's device-side USB; no host USB binding."""
from pathlib import Path
import asyncio,hashlib,importlib.util,json,struct,time
HERE=Path(__file__).resolve().parent
META=Path('/mnt/d/AzeraEmulators/ios-usb-session.json')
source=Path('/opt/vphone/src/vphone-linux/tools/vusb-usbip.py')
spec=importlib.util.spec_from_file_location('vusb',source);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
async def main():
    meta=json.loads(META.read_text());result={'passed':False,'time':time.time(),'physicalUSBTested':False,
        'scope':'Actual normal iOS guest USB controller through its QEMU chardev; descriptor requests only. No Linux USB/IP attachment, CE driver, lockdown pairing or TLS session is claimed.',
        'launch':meta,'producerSHA256':sha(Path(__file__)),'transportSHA256':sha(source)}
    for name,value in {**meta['sources'],**meta['derived']}.items():assert sha(Path(name))==value,name
    writer=None;pump=None
    try:
        reader,writer=await asyncio.wait_for(asyncio.open_unix_connection(meta['socket']),5)
        usb=module.VUSB(reader,writer);pump=asyncio.create_task(usb.run())
        await usb.reset(timeout=15)
        async def descriptor(value,size):return await usb.control(struct.pack('<BBHHH',0x80,6,value,0,size))
        device=await descriptor(0x100,18);assert len(device)==18 and device[:2]==b'\x12\x01'
        head=await descriptor(0x200,9);assert len(head)>=9 and head[:2]==b'\x09\x02'
        size=int.from_bytes(head[2:4],'little');assert 9<=size<=4096
        config=await descriptor(0x200,size);assert len(config)==size
        record,interfaces,endpoints=module.get_device_record(device,config)
        vid=int.from_bytes(device[8:10],'little');pid=int.from_bytes(device[10:12],'little')
        assert vid==0x05ac and pid not in (0x1227,0x1281),'Expected normal iOS USB, not DFU/recovery'
        result.update(passed=True,deviceDescriptor=device.hex(),configurationDescriptor=config.hex(),
            vendorID=f'{vid:04x}',productID=f'{pid:04x}',interfaces=[list(i) for i in interfaces],endpoints=endpoints)
    except Exception as error:result['error']=type(error).__name__+': '+str(error)
    finally:
        if pump:pump.cancel()
        if writer:writer.close();await writer.wait_closed()
        folder=HERE/'ios-usb-runs'/str(time.time_ns());folder.mkdir(parents=True)
        (folder/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
        (HERE/'ios-usb-validation.json').write_text(json.dumps(result,indent=2)+'\n')
        print(json.dumps(result,indent=2))
    if not result['passed']:raise SystemExit(1)
asyncio.run(main())
