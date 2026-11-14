"""Run released ARM scene callbacks; wake counters/CE/OEM transport are fixtures."""
from pathlib import Path
import sys,struct,json,hashlib
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
old=HERE.parent/'source-v10/validate-controller.py'
ns={'__file__':str(old)};code=old.read_text();exec(compile(code[:code.index('cases=[]')],str(old),'exec'),ns)
ns['animated_runtime'].DLL=HERE/'build/plugin-test.dll' if (HERE/'build/plugin-test.dll').exists() else HERE.parent/'AzeraSafeMenu-v1/AzeraScene.dll'
from elftools.elf.elffile import ELFFile
with (HERE/'build/plugin-symbols.elf').open('rb') as f:
    e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
class VoiceUI(ns['UI']):
    def __init__(self,*args,**kwargs):
        self.runtime_log_records=[];self.runtime_worker_jobs=[];self.posted_messages=[];self.fixture_api_calls=[];self.post_ok=True
        super().__init__(*args,**kwargs)
    def collect_pending_logs(self):
        # Mirror queue contents into the legacy fixture's virtual log view.
        # This is boundary-fixture consumption, not execution of OS file I/O.
        if not hasattr(self,'base'):return
        count=self.word('runtime_count');head=self.word('runtime_head')
        for _ in range(count):
            length=self.words(self.address('runtime_lengths')+head*4,1)[0]
            self.runtime_log_records.append(bytes(self.u.mem_read(self.address('runtime_queue')+head*1024,length*2)))
            head=(head+1)%56
        self.put(self.address('runtime_head'),head);self.put(self.address('runtime_count'),0)
        self.files[r'\DiskB\Azera-menu-runtime-00000001.txt']=b'\xff\xfe'+b''.join(self.runtime_log_records)
    def runtime_logs(self):
        self.collect_pending_logs()
        return '\n'.join(v.decode('utf-16-le',errors='ignore') for v in self.runtime_log_records)
    def call(self,address,*args):
        result=super().call(address,*args)
        if not self.depth:self.collect_pending_logs()
        return result
    def hook(self,u,address,size,data):
        name=self.shims[address];a=[u.reg_read(r) for r in ns['REGS']];self.fixture_api_calls.append(name)
        ret=None
        if name=='InterlockedExchange':ret=self.words(a[0],1)[0];self.put(a[0],a[1])
        elif name=='InterlockedIncrement':ret=self.words(a[0],1)[0]+1;self.put(a[0],ret)
        elif name=='CreateThread' and a[2]==self.address('runtime_writer'):
            self.runtime_worker_jobs.append(a[2]);ret=0xbeef10
        elif name=='PostMessageW':
            self.posted_messages.append(tuple(a));ret=int(self.post_ok)
        if ret is not None:
            u.reg_write(ns['UC_ARM_REG_R0'],ret&0xffffffff);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
        if name=='GetClassNameW':
            label=self.windows.get(a[0],{}).get('class','HyundaiMainFrame')[:a[2]-1]
            self.outwide(a[1],label);u.reg_write(ns['UC_ARM_REG_R0'],len(label));u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
        if name=='CreateThread' and a[2] in (self.address('bt_diag_copy'),self.address('bluetooth_owner_worker')):
            # Dedicated diagnostics validator executes the worker; unrelated UI
            # fixtures exercise the documented unavailable-worker fallback.
            u.reg_write(ns['UC_ARM_REG_R0'],0);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
        if name=='GetFileAttributesW' and self.wide(a[0])==r'\DiskB\AzeraSafeMenu-v1\AzeraVoice.exe':
            u.reg_write(ns['UC_ARM_REG_R0'],0xffffffff);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
        if name=='GetFileAttributesW' and self.wide(a[0])==r'\DiskB\AzeraSafeMenu-v1\AzeraWifiCheck.exe':
            u.reg_write(ns['UC_ARM_REG_R0'],0x80);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
        return super().hook(u,address,size,data)
    def address(self,name):return self.base+symbols[name]-0x10000
    def wake(self,recognized=1):self.call(self.address('kk_wake_reply'),recognized)
    def texts(self):return [c['text'] for c in self.commands if c['kind']=='text']
    def word(self,name):return self.words(self.address(name),1)[0]
cases=[];replies=['Yes?','How can I help you?',"My name's not Jarvis, but.. okay..",'You rang?',"I'm listening."]
x=VoiceUI();assert not x.word('reply_listening')
for reply in replies+[replies[0]]:
    x.wake();x.paint();assert reply not in x.texts() # typewriter starts blank
    x.clock_ms+=220;x.paint();short=x.texts()[0] if x.texts() else ''
    assert reply not in x.texts() or len(reply)<=3
    x.clock_ms+=1900;x.paint();assert reply in x.texts(),(reply,x.texts())
    assert all(t in x.texts() for t in ('Stop music','Resume music','Volume up','Volume down','Next','Previous'))
    assert not any(c.get('rect',[0,0])[1]==205 for c in x.commands if c['kind']=='text')
cases.append(dict(case='Five rotating replies, typewriter, six command chips and hidden station bar',passed=True))
expected=['lSoundSendMuteToggleCode','lSoundSendMuteToggleCode','lSoundSendVolumeUpCode','lSoundSendVolumeDnCode','lRadioSeekUp','lRadioSeekDown']
for i,name in enumerate(expected):
    x=VoiceUI();x.mute=-2 if i==1 else -1;x.wake();x.clock_ms+=250;x.requests.clear();x.touch(260+(i%3)*185,180+(i//3)*31)
    assert name in [n for n,_ in x.requests],(i,x.requests)
    assert not x.word('reply_listening')
    x.clock_ms+=1300;x.paint();assert 'Okay. Request sent!' in x.texts()
cases.append(dict(case='All six tap commands use actual OEM action wrappers and end attention',passed=True))
for i,packet in ((4,'c9025201'),(5,'c9025200')):
    x=VoiceUI();x.bt_status=1;x.authority=32;x.wake();x.clock_ms+=250;x.requests.clear();x.touch(260+(i%3)*185,180+(i//3)*31)
    assert x.bt_packets==[packet] and not any(n.startswith('lRadioSeek') for n,_ in x.requests)
cases.append(dict(case='Next/previous use Bluetooth packets only when music is the actual active source',passed=True))
for age in (0,179,10000,13000):
    x=VoiceUI();x.wake();x.clock_ms+=age;x.requests.clear();x.touch(260,180);assert not x.requests,(age,x.requests)
cases.append(dict(case='Tap disabled during entry animation and after attention expires',passed=True))
x=VoiceUI();x.wake(0);x.clock_ms+=500;x.requests.clear();x.touch(260,180);assert not x.requests and not x.word('reply_listening')
x.clock_ms+=3400;x.paint();assert not x.word('reply_active')
cases.append(dict(case='Manual KK preview does not arm commands and expires sooner',passed=True))
x=VoiceUI();x.wake();x.clock_ms+=10000;x.paint();assert not x.word('reply_active') and not x.word('reply_listening')
assert x.wide(x.address('glyph_title'))=='FM 99.50 MHz'
assert not any(c.get('rect',[0,0])[1]==205 for c in x.commands if c['kind']=='text')
cases.append(dict(case='Ten-second expiry restores animated frequency title; no station bar',passed=True))
class InitialAudioUI(VoiceUI):
    def __init__(self,mute,basic):
        self.initial_audio=(mute,basic);super().__init__()
    def hook(self,u,address,size,data):
        if self.shims[address] in ('lSoundGetMuteValue','lSoundGetBasicStatusReceived'):
            self.mute,self.basic=self.initial_audio
        return super().hook(u,address,size,data)
for mute,basic,expected in ((-1,1,[]),(-2,1,['lSoundSendMuteToggleCode','lSoundRequestBasicStatus']),(-3,1,['lSoundSendMuteToggleCode','lSoundRequestBasicStatus']),(-1,0,['lSoundRequestBasicStatus'])):
    x=InitialAudioUI(mute,basic)
    assert [n for n,_ in x.requests]==expected,(mute,basic,x.requests)
    x.requests.clear();x.advance(7);assert not x.requests
cases.append(dict(case='Known unmuted opening sends no power command; muted toggles once; unknown never toggles',passed=True))
x=VoiceUI();assert x.window()['parent']==42 and x.window()['style']==0x90000000
x.authority=1;x.frequency=8790;x.advance(7);assert x.wide(x.address('glyph_title'))=='FM 87.90 MHz'
x.authority=32;x.advance(7);assert x.wide(x.address('glyph_title'))=='Bluetooth'
cases.append(dict(case='Transient OEM shots do not parent popup; live OEM frequency/source changes rebuild title',passed=True))
class MainOwnerUI(VoiceUI):
    def __init__(self,foreign=False):self.foreign_owner=foreign;super().__init__()
    def hook(self,u,address,size,data):
        name=self.shims[address];a=[u.reg_read(r) for r in ns['REGS']];self.fixture_api_calls.append(name)
        ret=None
        if name=='InterlockedExchange':ret=self.words(a[0],1)[0];self.put(a[0],a[1])
        elif name=='InterlockedIncrement':ret=self.words(a[0],1)[0]+1;self.put(a[0],ret)
        elif name=='CreateThread' and a[2]==self.address('runtime_writer'):
            self.runtime_worker_jobs.append(a[2]);ret=0xbeef10
        elif name=='PostMessageW':
            self.posted_messages.append(tuple(a));ret=int(self.post_ok)
        if ret is not None:
            u.reg_write(ns['UC_ARM_REG_R0'],ret&0xffffffff);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
        ret=None
        if name=='GetModuleHandleW' and self.wide(a[0])=='osapi.dll':ret=88
        elif name=='GetProcAddressW' and a[0]==88:
            assert self.wide(a[1])=='osGetMainFrameWnd';ret=0x50dff0;self.shims[ret]='osGetMainFrameWnd'
        elif name=='osGetMainFrameWnd':ret=55
        elif name in ('IsWindow','IsWindowVisible') and a[0]==55:ret=1
        elif name=='GetWindowThreadProcessId' and a[0]==55:self.put(a[1],222 if self.foreign_owner else 111);ret=10
        elif name=='GetClientRect' and a[0]==55:u.mem_write(a[1],struct.pack('<4i',0,0,800,480));ret=1
        if ret is not None:u.reg_write(ns['UC_ARM_REG_R0'],ret);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
        return super().hook(u,address,size,data)
x=MainOwnerUI();assert x.window()['parent']==55 and x.window()['style']==0x90000000
cases.append(dict(case='Verified same-process full-size main frame preferred as popup owner',passed=True))
x=MainOwnerUI(True);assert x.window()['parent']==42
cases.append(dict(case='Foreign-process main frame rejected as popup owner',passed=True))
report=dict(method=__doc__,physicalHeadunitTested=False,sha256=hashlib.sha256(ns['animated_runtime'].DLL.read_bytes()).hexdigest(),cases=cases)
(HERE.parent/'safe-voice-ui-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
