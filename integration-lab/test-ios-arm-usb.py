"""Actual CE ARM USB driver -> live iOS VM; CE API tables/threads are declared fixtures."""
from pathlib import Path
import hashlib,json,struct,subprocess,time
ROOT=Path(__file__).resolve().parents[1];HERE=ROOT/'integration-lab'
base=ROOT/'iphone-usb/tests/arm_test.py';scope={'__file__':str(base)}
exec(base.read_text().split('results=[]')[0],scope)
Base=scope['VM'];REGS=scope['REGS'];R0=scope['UC_ARM_REG_R0'];PC=scope['UC_ARM_REG_PC'];LR=scope['UC_ARM_REG_LR'];SP=scope['UC_ARM_REG_SP']
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
peer=subprocess.Popen(['wsl','-d','VPhoneLab','--exec','python3','/mnt/c/Users/Matteo/Desktop/AzeraHeadunit/integration-lab/ios-usb-peer.py'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
trace=[];started=time.time();report={'passed':False,'started':started,'physicalUSBTested':False,'originalCEROMTested':False,
    'scope':'Actual ARM AzeraIPhone.dll and real normal iOS VM USB controller/mux/lockdown. CE OS/USB table, memory mapping, randomness, threads and completed-transfer boundaries are fixtures. No TLS, pairing, physical detach or original-ROM integration is claimed.'}
def request(**args):
    peer.stdin.write(json.dumps(args)+'\n');peer.stdin.flush();line=peer.stdout.readline()
    if not line:raise RuntimeError('Virtual USB peer ended: '+peer.stderr.read())
    answer=json.loads(line);trace.append({'request':args,'answer':answer,'time':time.time()})
    if 'error' in answer:raise RuntimeError(answer['error'])
    return answer
class Live(Base):
    def hook(self,u,a,size,ctx):
        name=self.shims.get(a)
        if name not in ('descriptor','vendor','openpipe','bulk'):return super().hook(u,a,size,ctx)
        v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<6I',u.mem_read(u.reg_read(SP),24)))
        self.calls.append(name);self.aborted=False
        if name=='descriptor':
            self.last_request='descriptor';setup=struct.pack('<BBHHH',0x80,6,(v[4]<<8)|v[5],0,v[7])
            data=bytes.fromhex(request(op='control',setup=setup.hex())['data']);assert len(data)<=v[7]
            u.mem_write(v[8],data);self.transferred=len(data);ret=20
        elif name=='vendor':
            self.last_request='vendor';setup=bytes(u.mem_read(v[4],8))
            data=bytes.fromhex(request(op='control',setup=setup.hex())['data']);u.mem_write(v[5],data);self.transferred=len(data);ret=20
        elif name=='openpipe':
            descriptor=bytes(u.mem_read(v[1],7));assert descriptor[2] in (1,0x81) and descriptor[3]==2
            ret=0x200+descriptor[2]
        else:
            self.last_request='bulk';ep=v[0]-0x200
            data=bytes(u.mem_read(v[5],v[4])) if not ep&128 else b''
            answer=request(op='transfer',endpoint=ep,length=v[4],data=data.hex());result=bytes.fromhex(answer['data'])
            if ep&128:u.mem_write(v[5],result)
            self.transferred=answer['bytes'];ret=20
        u.reg_write(R0,ret);u.reg_write(PC,u.reg_read(LR))
try:
    descriptors=request(op='prepare');scope['DEVICE']=bytes.fromhex(descriptors['device']);scope['CONFIG']=bytes.fromhex(descriptors['config'])
    vm=Live('live',command=3);assert vm.attach()==1 and vm.worker
    vm.call(vm.worker,[0]);result=vm.captured
    assert result and result['state']==9 and result['version']==2,result
    assert result['text']=='iPhone service confirmed over USB',result
    received=b''.join(bytes.fromhex(item['answer'].get('data','')) for item in trace if item['request'].get('op')=='transfer' and item['request'].get('endpoint')==0x81)
    assert b'com.apple.mobile.lockdown' in received,'Missing live lockdown service type in USB receive trace'
    report.update(passed=True,result=result,elapsedSeconds=time.time()-started,driverSHA256=sha(scope['PATH']),
        sourceSHA256={str(p.relative_to(ROOT)).replace('\\','/'):sha(p) for p in (Path(__file__),HERE/'ios-usb-peer.py',base)},
        descriptors=descriptors,transfers=trace)
except Exception as error:report.update(error=type(error).__name__+': '+str(error),transfers=trace)
finally:
    peer.stdin.close()
    try:peer.wait(timeout=10)
    except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=5)
    folder=HERE/'ios-arm-usb-runs'/str(time.time_ns());folder.mkdir(parents=True)
    (folder/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'ios-arm-usb-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('transfers','descriptors','sourceSHA256')},indent=2))
if not report['passed']:raise SystemExit(1)
