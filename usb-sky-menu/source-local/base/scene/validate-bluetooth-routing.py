"""Released ARM scene source request and confirmation/failure state machine."""
from pathlib import Path
import json,hashlib,struct
HERE=Path(__file__).resolve().parent
path=HERE/'validate-voice-ui.py';ns={'__file__':str(path)}
code=path.read_text();exec(compile(code[:code.index('\ncases=[]')],str(path),'exec'),ns)
api=ns['ns']
class RouteUI(ns['VoiceUI']):
    def __init__(self,mode='ready',blocked=None):
        self.route_blocked=blocked;super().__init__(mode)
    def hook(self,u,address,size,data):
        name=self.shims[address];a=[u.reg_read(r) for r in api['REGS']]
        ret=None
        if name=='SendMessageW':
            assert a[:3]==[901,0x4a,0];identifier,n,p=self.words(a[3],3)
            assert identifier==0 and n in (3,4);self.bt_packets.append(bytes(u.mem_read(p,n)).hex());ret=0
        elif name==self.route_blocked:ret=1 if name in ('lSoundGetVUIStatus','ITMUGetIsBTCall') else 0
        if ret is not None:
            u.reg_write(api['UC_ARM_REG_R0'],ret);u.reg_write(api['UC_ARM_REG_PC'],u.reg_read(api['UC_ARM_REG_LR']));return
        return super().hook(u,address,size,data)
    def select(self):self.touch(116,318)
    def poll(self):self.call(self.address('bluetooth_poll'))
    def status(self):return self.wide(self.word('bt_request_status'))
cases=[]
x=RouteUI();x.bt_status=1;x.select()
assert x.bt_packets==['c90101'] and x.word('bt_route_pending')==1 and x.authority==1
assert not any('SetSoundAuthority' in name or name=='lSystemModeChange' or name=='lUSBRequestModeStart' for name,_ in x.requests)
assert 'Connecting' in x.status();x.select();assert x.bt_packets==['c90101']
cases.append({'case':'one exact factory request; no local authority mutation, USB request or retry loop','passed':True})
x.clock_ms+=2000;x.authority=0x13;x.poll();assert x.word('bt_route_pending')==1
x.authority=32;x.poll();assert x.word('bt_route_pending')==0 and 'music active' in x.status()
cases.append({'case':'USB authority cannot confirm; changed valid OEM Bluetooth source confirms','passed':True})
x=RouteUI();x.bt_status=1;x.authority=32;x.select();assert not x.bt_packets
cases.append({'case':'already active Bluetooth sends no redundant request','passed':True})
for blocked in ('lSoundGetVUIStatus','ITMUGetIsBTCall','lSoundGetBasicStatusReceived'):
    x=RouteUI(blocked=blocked);x.bt_status=1;x.select();assert not x.bt_packets and not x.word('bt_route_pending')
cases.append({'case':'unknown or busy voice/call/sound state holds selection','passed':True})
x=RouteUI(blocked='lTMUGetReceiveBasicStatus');x.bt_status=1;x.select();assert x.bt_packets==['c90101']
cases.append({'case':'normal idle call-type enum0 is not mistaken for absent status','passed':True})
for state in (2,0,255):
    x=RouteUI();x.bt_status=state;x.select();assert x.bt_packets==['c90101'] and x.word('bt_route_pending')
    x.poll();assert x.word('bt_route_pending') # factory source activation can establish stream
    x.authority=32;x.poll();assert x.word('bt_route_pending') # module/source alone never music success
    x.bt_status=1;x.poll();assert 'music active' in x.status()
x=RouteUI(blocked='lSystemGetBTModlStatus');x.select();assert not x.bt_packets
x=RouteUI(blocked='lSystemGetBTModlStatus');x.bt_status=1;x.select()
assert x.bt_packets==['c90101'] and x.word('bt_route_pending') and x.authority==1
x.select();x.poll();assert x.bt_packets==['c90101'] and x.word('bt_route_pending')
x.authority=32;x.basic=0;x.poll();assert 'music active' not in x.status()
x=RouteUI(blocked='lSystemGetBTModlStatus');x.bt_status=1;x.select();x.authority=32;x.poll()
assert 'music active' in x.status()
cases.append({'case':'Connected OEM music permits one request despite stale module0; no retry or unknown-state fabricated confirmation','passed':True})
x=RouteUI('transportfail');x.bt_status=1;x.select();assert not x.bt_packets
cases.append({'case':'module/controller required; initial stream unavailable can establish through factory, never confirms alone','passed':True})
x=RouteUI();x.bt_status=1;x.select();x.clock_ms+=6001;x.poll()
assert 'could not start' in x.status() and not x.word('bt_route_pending') and x.authority==1
x.select();assert x.bt_packets==['c90101','c90101']
cases.append({'case':'timeout reports failure and allows explicit retry only','passed':True})
x=RouteUI();x.bt_status=1;x.select();x.bt_status=2;x.poll();assert 'disconnected' in x.status() and not x.word('bt_route_pending')
x=RouteUI();x.bt_status=1;x.select();x.route_blocked='ITMUGetIsBTCall';x.poll();assert 'unavailable during voice/call' in x.status()
cases.append({'case':'disconnect and factory call interrupt pending confirmation','passed':True})
x=RouteUI();x.bt_status=1;x.select();x.touch(700,435);assert not x.word('bt_route_pending') and x.bt_packets==['c90101']
cases.append({'case':'close cancels local wait without resetting audio route','passed':True})
x=RouteUI();x.bt_status=1;x.select();pointer=0x71a000;copy=pointer+32
x.u.mem_write(pointer,b'\xe0\x02\x14\xc9');x.u.mem_write(copy,struct.pack('<III',0,4,pointer))
message=pointer+64;x.u.mem_write(message,struct.pack('<6I',0,0x4a,0,copy,x.clock_ms,0))
x.call(x.address('MatM_WndProc'),message);assert x.word('bt_route_source_events')==1 and x.word('bt_route_pending')==1
x.poll();assert x.word('bt_route_pending')==1 # packet alone cannot fabricate source
x.authority=32;x.poll();assert 'music active' in x.status()
cases.append({'case':'passive OEM source notification recorded; packet alone never fabricates cache or success','passed':True})
x=RouteUI();x.u.mem_write(pointer,b'\xc9\x05\x07\x01\x00\x00\x00');x.u.mem_write(copy,struct.pack('<III',0,7,pointer));x.u.mem_write(message,struct.pack('<6I',0,0x4a,0,copy,x.clock_ms,0))
x.call(x.address('MatM_WndProc'),message)
contents=x.runtime_logs()
assert 'device=201 function=7 value=1' in contents,repr(contents[-2000:])
cases.append({'case':'actual seven-byte Bluetooth music status observed without consuming notification','passed':True})
x=RouteUI();x.bt_status=1;x.call(x.address('bluetooth_transport'),1)
assert not x.bt_packets and 'Select Bluetooth' in x.status()
x.authority=32;x.call(x.address('bluetooth_transport'),1)
assert x.bt_packets==['c9025201'] and 'BT skip delivery:' in x.runtime_logs()
x.call(x.address('bluetooth_transport'),0);assert x.bt_packets==['c9025201','c9025200']
cases.append({'case':'Exact skips only for active Bluetooth source; delivery telemetry never claims song-change acknowledgement','passed':True})
for blocked in ('lSoundGetVUIStatus','ITMUGetIsBTCall'):
    x=RouteUI(blocked=blocked);x.bt_status=1;x.authority=32;x.call(x.address('bluetooth_transport'),1)
    assert not x.bt_packets and 'voice/call' in x.status()
cases.append({'case':'Bluetooth skip held during factory voice or call even with music connected','passed':True})
report={'passed':True,'method':__doc__,'sha256':hashlib.sha256(api['animated_runtime'].DLL.read_bytes()).hexdigest(),'cases':cases,'physicalAudioVerified':False}
(HERE.parent/'safe-bluetooth-routing-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
