"""Unchanged production ARM DLL -> real iOS virtual USB, pairing and TLS.
CE APIs and completion scheduling remain fixtures; no mode switch is forwarded.
"""
from pathlib import Path
import hashlib,json,os,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];HERE=ROOT/'integration-lab'
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from unicorn.arm_const import UC_ARM_REG_CPSR
base=ROOT/'iphone-usb/tests/mirror_arm_test.py';scope={'__file__':str(base)}
exec(base.read_text().split('results=[]')[0],scope)
Base=scope['VM'];REGS=scope['REGS'];R0=scope['UC_ARM_REG_R0'];PC=scope['UC_ARM_REG_PC'];LR=scope['UC_ARM_REG_LR'];SP=scope['UC_ARM_REG_SP']
meta=json.loads(Path('D:/AzeraEmulators/ios-pairing/session.json').read_text())
pair=Path(meta['run'].replace('/mnt/d/','D:/',1))/'identity/AzeraIPhone.pair';assert pair.is_file()
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
peer=subprocess.Popen(['wsl','-d','VPhoneLab','--exec','python3','/mnt/c/Users/Matteo/Desktop/AzeraHeadunit/integration-lab/ios-usb-peer.py','--coordinated-clock'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
transfers=[];started=time.time()
report={'passed':False,'started':started,'physicalPhoneTested':False,'originalCEROMTested':False,
    'coordinatedGuestClocks':True,
    'scope':'Unchanged production ARM DLL against real iOS virtual USBmux/lockdown and TLS with the separately consented lab identity. iOS QEMU pauses between USB requests while Unicorn interprets CE instructions. CE USB/OS APIs, synchronous completion and virtual ticks are fixtures; RNG draws host OS entropy. SET_MODE is withheld after TLS. No physical timing, capture mode or app data is claimed.'}
def request(**args):
    peer.stdin.write(json.dumps(args)+'\n');peer.stdin.flush();line=peer.stdout.readline()
    if not line:raise RuntimeError('Live USB peer ended: '+peer.stderr.read())
    answer=json.loads(line)
    transfers.append({'op':args['op'],'endpoint':args.get('endpoint'),'length':args.get('length'),'setup':args.get('setup'),'bytes':answer.get('bytes'),'time':time.time()})
    if 'error' in answer:raise RuntimeError(answer['error'])
    return answer
class Live(Base):
    def enumerate(self,phase):
        self.phase=4;self.device=bytes.fromhex(descriptors['device']);self.configs=[bytes.fromhex(descriptors['config'])];self.active=descriptors['active']
        self.u.mem_write(self.info,struct.pack('<I',32)+self.device+b'\0\0'+struct.pack('<II',0,0x714000))
        self.u.mem_write(0x714000,struct.pack('<I',28)+self.configs[0][:9]+b'\0'*15)
    def call(self,address,args):
        sp=0x8ff000
        for i,r in enumerate(REGS):self.u.reg_write(r,args[i] if i<len(args) else 0)
        for i,v in enumerate(args[4:]):self.put(sp+i*4,v)
        self.u.reg_write(SP,sp);self.u.reg_write(LR,0x50fff0)
        for chunk in range(180):
            self.u.emu_start(address,0,count=100000000)
            if self.u.reg_read(PC)==0x50fff0:break
            address=self.u.reg_read(PC)|(1 if self.u.reg_read(UC_ARM_REG_CPSR)&32 else 0)
            print('ARM TLS continuation',chunk+1,'stage',self.get(self.mirror+45*4)&65535,flush=True)
        assert self.u.reg_read(PC)==0x50fff0,'ARM crypto instruction budget'
        return self.u.reg_read(R0)
    def hook(self,u,a,size,ctx):
        name=self.shims.get(a)
        if name not in ('descriptor','vendor','openpipe','bulk','CryptGenRandom'):return super().hook(u,a,size,ctx)
        v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<6I',u.mem_read(u.reg_read(SP),24)));self.calls.append(name)
        self.aborted=False
        if name=='CryptGenRandom':u.mem_write(v[2],os.urandom(v[1]));ret=1
        elif name=='descriptor':
            self.last='descriptor';setup=struct.pack('<BBHHH',0x80,6,(v[4]<<8)|v[5],0,v[7]);data=bytes.fromhex(request(op='control',setup=setup.hex())['data'])
            assert len(data)<=v[7];u.mem_write(v[8],data);self.transferred=len(data);ret=20
        elif name=='vendor':
            self.last='vendor';setup=bytes(u.mem_read(v[4],8))
            if setup[0]==0xc0 and setup[1]==0x52:
                self.mode_withheld=True;self.put(self.stopaddr,1);self.transferred=0;ret=0
            else:
                data=bytes.fromhex(request(op='control',setup=setup.hex())['data']);u.mem_write(v[5],data);self.transferred=len(data);ret=20
        elif name=='openpipe':
            descriptor=bytes(u.mem_read(v[1],7));assert descriptor[2] in (1,0x81) and descriptor[3]==2;ret=0x200+descriptor[2]
        else:
            self.last='bulk';ep=v[0]-0x200;data=bytes(u.mem_read(v[5],v[4])) if not ep&128 else b''
            answer=request(op='transfer',endpoint=ep,length=v[4],data=data.hex());data=bytes.fromhex(answer['data'])
            if ep&128:u.mem_write(v[5],data)
            self.transferred=answer['bytes'];ret=20
        u.reg_write(R0,ret);u.reg_write(PC,u.reg_read(LR))
try:
    descriptors=request(op='prepare');vm=Live(4,'live_tls');vm.hostfile=pair.read_bytes();vm.mode_withheld=False
    assert vm.attach()==1;vm.run_worker()
    from read_mirror import decode
    raw=vm.files['AzeraIPhone-run-00000001-mirror.bin'];decoded=decode(raw)
    report['tls']=decoded['summary']['tls_handshake'];report['trust']=next((r['trust'] for r in decoded['attempt_log'] if r.get('trust')=='TLS session open'),None)
    assert report['trust']=='TLS session open' and vm.mode_withheld,report
    report.update(passed=True,modeRequestWithheld=True,driverSHA256=sha(scope['PATH']),pairSHA256=sha(pair),
        sourceSHA256={str(p.relative_to(ROOT)).replace('\\','/'):sha(p) for p in (Path(__file__),HERE/'ios-usb-peer.py',base,ROOT/'iphone-usb/tools/read_mirror.py')},elapsedSeconds=time.time()-started)
except Exception as error:report['error']=type(error).__name__+': '+str(error)
finally:
    peer.stdin.close()
    try:peer.wait(timeout=10)
    except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=5)
    folder=HERE/'ios-arm-tls-runs'/str(time.time_ns());folder.mkdir(parents=True)
    if 'raw' in globals():(folder/'mirror.bin').write_bytes(raw);(folder/'mirror.json').write_text(json.dumps(decoded,indent=2)+'\n')
    report['transfers']=transfers;report['finished']=time.time();report['run']=str(folder)
    (folder/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'ios-arm-tls-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('transfers','sourceSHA256')},indent=2))
if not report['passed']:raise SystemExit(1)
