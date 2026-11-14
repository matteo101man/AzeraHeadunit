from pathlib import Path
import importlib.util,struct,json
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('oldproof',ROOT/'usb-sky-menu/source-v10/validate-installer.py')
old=importlib.util.module_from_spec(spec);spec.loader.exec_module(old)
from unicorn.arm_const import *
from unicorn import UC_HOOK_MEM_READ,UC_HOOK_MEM_WRITE
FOLDER=old.FOLDER;TARGET=old.TARGET;PENDING=FOLDER+'\\MatMessage.safe-pending-v1';FAILED=FOLDER+'\\MatMessage.safe-failed-v1'
PAYLOAD=(ROOT/'usb-sky-menu/AzeraSafeMenu-v1/MatMessage.dll').read_bytes()
class Device(old.ProofDevice):
    def __init__(self,mode='normal',files=None,dirs=None,answers=None,base=0x10000,binary=None):
        old.module.Device.__init__(self,base,mode,binary or ROOT/'usb-sky-menu/AzeraSafeMenu-v1/AzeraMenuInstall.exe')
        self.dirs={'\\DiskA','\\DiskA2','\\DiskA3','\\DiskB'}|set(dirs or [])
        self.files={'\\DiskA\\Application\\UComH_New.EXE':b'OEM',**(files or {})};self.original=dict(self.files)
        self.answers=list(answers or [6]);self.ops=[];self.launched=[];self.demo=False
        for i,name in enumerate(('CreateToolhelp32Snapshot','Process32First','Process32Next','CloseToolhelp32Snapshot')):
            self.shims[0x50d000+i*4]=name;self.optional[name]=0x50d000+i*4
        self.u.hook_add(UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE,self.aligned)
    def hook(self,u,addr,size,data):
        name=self.shims[addr];a=[u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)];sp=u.reg_read(UC_ARM_REG_SP);ret=1
        if name=='LoadLibraryW':assert self.wide(a[0])=='toolhelp.dll';ret=0 if self.mode=='toolhelp-missing' else 99
        elif name=='FreeLibrary':assert a[0]==99
        elif name=='GetProcAddressW' and a[0]==99:ret=0 if self.mode=='toolhelp-export-missing' else self.optional.get(self.wide(a[1]),0)
        elif name=='CreateToolhelp32Snapshot':assert a[:2]==[0x40000002,0];ret=0xffffffff if self.mode=='snapshot' else self.handle(['snapshot','',0])
        elif name in ('Process32First','Process32Next'):
            if name=='Process32First':
                assert self.words(a[1],1)[0]==564
                self.outwide(a[1]+36,'HGAMedia.exe' if self.mode=='running' else 'explorer.exe')
                ret=int(self.mode!='enumerate')
            else:self.error=18;ret=0
        elif name=='CloseToolhelp32Snapshot':assert self.handles[a[0]][0]=='snapshot';self.handles.pop(a[0]);ret=int(self.mode!='snapshot-close-fail')
        elif name=='CreateFileW':
            p=self.wide(a[0]);creation=self.words(sp,1)[0]
            assert p in (TARGET,PENDING) or old.islog(p)
            self.ops.append(('open',p,a[1],creation))
            if a[1]==0x80000000:
                assert creation==3
                ret=self.handle(['read',p,0]) if p in self.files else 0xffffffff
            else:
                assert a[1]==0x40000000 and creation==1 and p!=TARGET,'Never write active boot path'
                if p in self.files:ret=0xffffffff
                elif self.mode=='nolog' and old.islog(p):self.error=112;ret=0xffffffff
                else:self.files[p]=b'';ret=self.handle(['write',p,0]);self.writes.append(('create',p))
        elif name=='WriteFile' and self.handles[a[0]][1]==PENDING:
            chunk=bytes(u.mem_read(a[1],a[2]));n=17 if self.mode in ('short','interrupted') else len(chunk)
            self.files[PENDING]+=chunk[:n];self.put(a[3],n)
            if self.mode=='interrupted':self.exited=True;self.exitcode=99;u.emu_stop();return
        elif name=='FlushFileBuffers' and self.handles[a[0]][1]==PENDING:ret=int(self.mode!='flush')
        elif name=='CloseHandle' and self.handles[a[0]][1]==PENDING:self.handles.pop(a[0]);ret=int(self.mode!='close')
        elif name=='ReadFile' and self.handles[a[0]][1] in (PENDING,TARGET):
            h=self.handles[a[0]];chunk=self.files[h[1]][h[2]:h[2]+a[2]]
            if (self.mode=='readback' and h[1]==PENDING) or (self.mode in ('active-readback','quarantine-fail') and h[1]==TARGET):ret=0;chunk=b''
            if chunk:u.mem_write(a[1],chunk)
            self.put(a[3],len(chunk));h[2]+=len(chunk)
        elif name=='MoveFileW':
            src,dst=map(self.wide,a[:2]);assert (src,dst) in ((PENDING,TARGET),(TARGET,FAILED));self.ops.append(('rename',src,dst))
            if self.mode=='rename' or (self.mode=='quarantine-fail' and src==TARGET):ret=0
            elif dst in self.files:ret=0
            else:self.files[dst]=self.files.pop(src)
        else:return super().hook(u,addr,size,data)
        u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    def run(self):
        self.u.emu_start(self.entry,0,count=30000000);assert self.exited
        if self.mode!='interrupted':assert not self.handles
        for p,v in self.original.items():
            if p!=TARGET:assert self.files[p]==v
        return self
results=[]
for mode in ('normal','short','interrupted','flush','close','readback','rename','active-readback','quarantine-fail','snapshot','enumerate','running','nolog','toolhelp-missing','toolhelp-export-missing','snapshot-close-fail'):
    d=Device(mode,files={FOLDER+'\\MatMessage.damaged-v7-00000001':b'preserve'},dirs={FOLDER}).run()
    if mode=='normal':assert d.files[TARGET]==PAYLOAD and PENDING not in d.files
    elif mode=='quarantine-fail':assert d.files[TARGET]==PAYLOAD and any('CRITICAL' in x for x in d.dialogs)
    else:assert TARGET not in d.files
    if mode=='active-readback':assert d.files[FAILED]==PAYLOAD
    results.append({'case':mode,'passed':True})
for name,files in [('active-exists',{TARGET:b'old'}),('pending-exists',{PENDING:b'old'}),('failed-exists',{FAILED:b'old'})]:
    d=Device(files=files,dirs={FOLDER}).run();assert not any(x[0]=='rename' for x in d.ops);results.append({'case':name,'passed':True})
d=Device(files={TARGET:PAYLOAD,FOLDER+'\\MatMessage.damaged-v7-00000001':b'preserve'},dirs={FOLDER},answers=[7,6]).run();assert TARGET not in d.files and FOLDER in d.dirs
results.append({'case':'matching-remove-preserves-quarantine','passed':True})
import hashlib
previous=ROOT/'analysis/device-results/safe-menu-car-20261007/installed-loader-before-update.dll'
if previous.is_file():
    prior=previous.read_bytes();assert hashlib.sha256(prior).hexdigest()=='aac15ddd5a91840b93c0ef6d93397e66b89c6a01fd80f8c811e0d2c51c7e42be'
    d=Device(files={TARGET:prior,FOLDER+'\\MatMessage.damaged-v7-00000001':b'preserve'},dirs={FOLDER},answers=[7,6]).run();assert TARGET not in d.files
    results.append({'case':'main installer removes exact initial loader and preserves quarantine', 'passed':True})
feedback=(ROOT/'analysis/device-results/safe-menu-car-20261007/car-feedback-loader-before-bt-routing.dll').read_bytes()
assert hashlib.sha256(feedback).hexdigest()=='eb718e4845846f81ddc92496938df828bb61913c7766fa91804d8be5dfdbb597'
d=Device(files={TARGET:feedback},dirs={FOLDER},answers=[7,6]).run();assert TARGET not in d.files
results.append({'case':'main installer removes exact car-feedback loader','passed':True})
routing=(ROOT/'analysis/device-results/safe-menu-car-20261007/bt-routing-loader-before-menu.dll').read_bytes()
assert hashlib.sha256(routing).hexdigest()=='6039db4a1c126ae4081c757da97698e705a8dbda0f954c78a8a34e78d1ffa1b2'
d=Device(files={TARGET:routing},dirs={FOLDER},answers=[7,6]).run();assert TARGET not in d.files
results.append({'case':'main installer removes exact Bluetooth-routing loader','passed':True})
menu=(ROOT/'analysis/device-results/safe-menu-car-20261007/bt-menu-loader-before-background-read.dll').read_bytes()
assert hashlib.sha256(menu).hexdigest()=='448e91ada23c5d3986e2be4712701347f71bbf61161270afa049ba03adf1abac'
d=Device(files={TARGET:menu},dirs={FOLDER},answers=[7,6]).run();assert TARGET not in d.files
results.append({'case':'main installer removes exact initial Bluetooth-menu loader','passed':True})
background=(ROOT/'analysis/device-results/safe-menu-car-20261007/bt-background-loader-before-diagnostics.dll').read_bytes()
assert hashlib.sha256(background).hexdigest()=='09177c18ed2503417e5acec3f54b6f0b238d217d0ee55cd87ec1b02d7074e198'
d=Device(files={TARGET:background},dirs={FOLDER},answers=[7,6]).run();assert TARGET not in d.files
results.append({'case':'main installer removes exact background Bluetooth-menu loader','passed':True})
diagnostics=(ROOT/'analysis/device-results/safe-menu-car-20261007/bt-diagnostics-loader-before-live-state.dll').read_bytes()
assert hashlib.sha256(diagnostics).hexdigest()=='2f54e95d984f8b8e7a7a9473d41ded2cc047cf243fbb79fb94d860c5e3e1e1dc'
d=Device(files={TARGET:diagnostics},dirs={FOLDER},answers=[7,6]).run();assert TARGET not in d.files
results.append({'case':'main installer removes exact car-tested Bluetooth-diagnostics loader','passed':True})
live=(ROOT/'analysis/device-results/safe-menu-car-20261007/live-status-loader-before-heron-splash.dll').read_bytes()
assert hashlib.sha256(live).hexdigest()=='3abe133e24de9c15daf56ac84a307bcf8419759b1faf6e8e38ac979e73dba6bd'
d=Device(files={TARGET:live},dirs={FOLDER},answers=[7,6]).run();assert TARGET not in d.files
results.append({'case':'main installer removes exact live-status safe loader','passed':True})
heron=(ROOT/'analysis/device-results/safe-menu-car-20261007/heron-loader-before-responsive-status.dll').read_bytes()
assert hashlib.sha256(heron).hexdigest()=='2f431d3300dba23f39f53eb29ce013bf33d17269b684a8890e1639c55449969c'
d=Device(files={TARGET:heron},dirs={FOLDER},answers=[7,6]).run();assert TARGET not in d.files
results.append({'case':'main installer removes exact heron-splash safe loader','passed':True})
for label,loader in [('changed',PAYLOAD[:-1]+bytes([PAYLOAD[-1]^1])),('truncated',PAYLOAD[:-1]),('appended',PAYLOAD+b'x'),('unrelated',b'OEM')]:
    d=Device(files={TARGET:loader},dirs={FOLDER},answers=[7,6]).run();assert d.files[TARGET]==loader
    results.append({'case':'remove-refuses-'+label,'passed':True})
d=Device('running',files={TARGET:PAYLOAD},dirs={FOLDER},answers=[7,6]).run();assert d.files[TARGET]==PAYLOAD
results.append({'case':'remove-refuses-running-factory','passed':True})
class ChangedAfterConfirm(Device):
    def hook(self,u,addr,size,data):
        if self.shims[addr]=='MessageBoxW' and 'Remove the recognized safe' in self.wide(u.reg_read(UC_ARM_REG_R1)):
            if self.mode=='change-after-confirm':self.files[TARGET]=b'changed during confirmation'
            else:self.mode='running'
        return super().hook(u,addr,size,data)
for mode in ('change-after-confirm','factory-starts-after-confirm'):
    d=ChangedAfterConfirm(mode,files={TARGET:PAYLOAD},dirs={FOLDER},answers=[7,6]).run();assert TARGET in d.files
    results.append({'case':mode,'passed':True})
report={'method':'Actual ARM machine code with alignment checks and fault-injected CE filesystem/process APIs','physical_device_tested':False,'cases':results}
(ROOT/'usb-sky-menu/safe-installer-arm-validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,indent=2))
