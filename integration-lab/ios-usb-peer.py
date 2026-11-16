"""Local JSON/hex adapter to the actual iOS VM USB controller, no phone protocol peer."""
from pathlib import Path
import asyncio,contextlib,importlib.util,json,struct,sys
source=Path('/opt/vphone/src/vphone-linux/tools/vusb-usbip.py')
spec=importlib.util.spec_from_file_location('vusb',source);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
async def main():
    meta=json.loads(Path('/mnt/d/AzeraEmulators/ios-usb-session.json').read_text())
    reader,writer=await asyncio.open_unix_connection(meta['socket']);usb=module.VUSB(reader,writer)
    pump=asyncio.create_task(usb.run());count=0
    clock=None
    if '--coordinated-clock' in sys.argv:
        sys.path.insert(0,'/opt/vphone/src/vphone-linux/tools')
        from qmp import Qmp
        clock=Qmp(meta['qmp']);clock.s.settimeout(8)
        assert clock.cmd('query-status')['return']['running'],'Refuse to take over an already paused VM'
    def clock_command(name):
        if clock:
            result=clock.cmd(name)
            if 'error' in result:raise RuntimeError('VM clock command failed: '+str(result['error']))
    try:
        while line:=await asyncio.to_thread(sys.stdin.readline):
            try:
                # The CE instruction interpreter runs between requests. Freeze
                # the other guest's clock during that host-only execution time.
                clock_command('cont')
                request=json.loads(line);count+=1;assert count<=1024
                op=request['op'];stage=op
                if op=='prepare':
                    stage='reset';await usb.reset(timeout=15)
                    async def control(t,r,v,n):return await usb.control(struct.pack('<BBHHH',t,r,v,0,n))
                    stage='device-descriptor';device=await control(0x80,6,0x100,18)
                    assert len(device)==18 and device[8:12]==bytes.fromhex('ac05a812') and device[17]==1
                    stage='configuration-header';head=await control(0x80,6,0x200,9);size=int.from_bytes(head[2:4],'little');assert 9<=size<=4096
                    stage='configuration-descriptor';config=await control(0x80,6,0x200,size);assert len(config)==size and config[9:18][2:8]==bytes.fromhex('000002fffe02')
                    stage='set-address';await control(0,5,1,0);stage='set-configuration';await control(0,9,config[5],0)
                    current=await control(0x80,8,0,1);assert current==config[5:6]
                    response={'device':device.hex(),'config':config.hex(),'active':current[0]}
                elif op=='control':
                    setup=bytes.fromhex(request['setup']);assert len(setup)==8
                    assert setup[0]&0x80,'Driver diagnostic may issue only IN control requests'
                    response={'data':(await usb.control(setup)).hex()}
                elif op=='transfer':
                    ep=request['endpoint'];size=request['length'];assert 0<size<=32768 and ep in (1,0x81)
                    data=bytes.fromhex(request.get('data',''));assert not data or len(data)==size
                    answer=await usb.transfer(ep&127,bool(ep&128),data,max_length=size)
                    response={'data':answer.hex(),'bytes':len(answer) if ep&128 else size}
                else:raise ValueError('Unknown peer operation')
                clock_command('stop')
                print(json.dumps(response),flush=True)
            except Exception as error:
                clock_command('cont')
                print(json.dumps({'error':type(error).__name__+': '+str(error),'stage':stage}),flush=True);break
    finally:
        clock_command('cont')
        if clock:clock.f.close();clock.s.close()
        pump.cancel()
        with contextlib.suppress(asyncio.CancelledError,asyncio.IncompleteReadError):await pump
        writer.close();await writer.wait_closed()
asyncio.run(main())
