"""Production ARM managed Bluetooth lifecycle/envelopes; original ARM registration.
No native processes, hardware emulation, owner exceptions or executable builds.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
BUILD=HERE/'build/bluetooth-host-tests';BUILD.mkdir(parents=True,exist_ok=True)
code=r'''
#include "../../runtime/bluetooth-host.c"
#include "../../../../analysis/prototypes/bt-owner-bridge/protocol.h"
typedef char ABHeaderLayout[(sizeof(AB_REQUEST)==24)?1:-1];
typedef char ABDialLayout[(sizeof(AB_DIAL_REQUEST)==64)?1:-1];
typedef char CopyLayout[(sizeof(GM_BT_HOST_REQUEST)==sizeof(AB_DIAL_REQUEST))?1:-1];
GM_BT_HOST host;GM_BT_HOST_LAUNCH proof;GM_U8 packet[257];GM_U32 now;
void Entry(void){}
void Reset(void){gm_bt_host_reset(&host);bt_zero(&proof,sizeof(proof));proof.pcom_pid=11;proof.neo_pid=12;proof.pcom_thread=21;proof.neo_thread=22;proof.exact_images_verified=proof.owned_processes=proof.exclusive_com4=1;now=100;}
void Proof(GM_U32 i,GM_U32 v){((GM_U32*)&proof)[i]=v;}
GM_U32 Begin(GM_U32 epoch,GM_U32 mim){return gm_bt_host_begin(&host,epoch,mim,&proof,now);}
GM_U32 Endpoint(GM_U32 role,GM_U32 window,GM_U32 pid,GM_U32 thread){return gm_bt_host_endpoint(&host,host.epoch,role,window,pid,thread);}
GM_U32 Registration(GM_U32 role,GM_U32 window,GM_U32 tag,GM_U32 n){return gm_bt_host_registration(&host,host.epoch,role,window,tag,packet,n);}
GM_U32 Observe(GM_U32 epoch,GM_U32 bits){return gm_bt_host_observe(&host,epoch,bits);}
GM_U32 Usable(void){return gm_bt_host_usable(&host);}
GM_U32 Request(GM_U32 epoch,GM_U32 mim,GM_U32 tag,GM_U32 n){return gm_bt_host_request(&host,epoch,mim,tag,packet,n,now);}
GM_U32 Response(GM_U32 epoch,GM_U32 window,GM_U32 sequence,GM_U32 value){return gm_bt_host_response(&host,epoch,window,sequence,value);}
void Tick(GM_U32 at){now=at;gm_bt_host_tick(&host,now);}
void Now(GM_U32 at){now=at;}
void Stop(void){gm_bt_host_stop(&host);}
GM_U32 Drained(GM_U32 gone,GM_U32 joined,GM_U32 closed){return gm_bt_host_drained(&host,gone,joined,closed);}
GM_U32 Value(GM_U32 i){return i==0?host.phase:i==1?host.epoch:i==2?host.registration:i==3?host.evidence:i==4?host.result:i==5?host.pending:i==6?host.request_sequence:i==7?host.revision:i==8?host.last_response:host.request.number[0];}
'''
(BUILD/'harness.c').write_text(code)
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fshort-wchar','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],[str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]):
 r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for address,data in sections:cpu.mem_write(address,data)
def invoke(u,entry,*args):
 for reg,arg in zip(regs,args):u.reg_write(reg,arg&0xffffffff)
 u.reg_write(UC_ARM_REG_SP,0x71ef00);u.reg_write(UC_ARM_REG_LR,0x71fff0 if u is not cpu else 0x8fff0)
 end=u.reg_read(UC_ARM_REG_LR);u.emu_start(entry,end,count=300000);assert u.reg_read(UC_ARM_REG_PC)==end
 return u.reg_read(UC_ARM_REG_R0)
def call(name,*args):return invoke(cpu,symbols[name],*args)
cases=[];original_cases=[];traces=[]
def check(name,ok,original=False):
 if not ok:raise AssertionError(name)
 (original_cases if original else cases).append(name)
def value(i):return call('Value',i)
def data(p):cpu.mem_write(symbols['packet'],bytes(p))
def reg(role,window,tag,p):data(p);return call('Registration',role,window,tag,len(p))
def ready():
 call('Reset');assert call('Begin',1,9)==1
 for args in ((1,101,11,21),(2,102,12,22),(3,103,12,22)):assert call('Endpoint',*args)==1
 for args in ((2,102,102,b'\x30'),(1,101,0,b'\x30\x31'),(2,102,0,b'\x30\x32'),(1,101,101,b'\xc9')):assert reg(*args)==1
 assert call('Observe',1,511)==0 and call('Usable')==1
def request(op=1,a=0,seq=1,number=None,tag=None,header=None):
 p=struct.pack('<6I',0x41425431,1,64 if number is not None else 24,seq,op,a) if header is None else header
 if number is not None:p+=number
 data(p);return call('Request',1,9,tag if tag is not None else 0x41425432 if number is not None else 0x41425431,len(p))
call('Reset');check('initial off unusable',value(0)==0 and call('Usable')==0)
for epoch,mim in ((0,9),(1,0)):
 call('Reset');check('zero ownership epoch '+str((epoch,mim)),call('Begin',epoch,mim)==3)
for i,v in ((0,0),(1,0),(1,11),(2,0),(3,0),(3,21),(4,0),(4,2),(5,0),(5,2),(6,0),(6,2),(7,1),(8,1)):
 call('Reset');call('Proof',i,v);check('reject unowned/unknown service proof '+str((i,v)),call('Begin',1,9)==8 and value(0)==0)
call('Reset');check('managed begin not usable',call('Begin',1,9)==1 and call('Usable')==0);check('single active pair',call('Begin',2,9)==4)
for args in ((0,101,11,21),(4,101,11,21),(1,0,11,21),(1,101,12,21),(1,101,11,22),(3,103,11,22),(3,103,12,21)):
 check('endpoint mismatch '+str(args),call('Endpoint',*args) in (3,8))
check('pcom endpoint',call('Endpoint',1,101,11,21)==1);check('duplicate endpoint',call('Endpoint',1,101,11,21)==8)
check('cross-role window collision',call('Endpoint',2,101,12,22)==8)
check('neo endpoint',call('Endpoint',2,102,12,22)==1);check('bridge primary thread',call('Endpoint',3,103,12,22)==1)
revision=value(7)
for args in ((1,101,0,b'\x30\x31'),(2,102,102,b''),(2,102,102,b'\x30\x00\x00'),(2,103,102,b'\x30'),(2,102,0,b'\x30'),(1,101,101,b'\xc9'),(2,102,0,b'\x30\x32')):
 check('reject malformed/order/sender '+str(args),reg(*args) in (3,8) and value(7)==revision)
check('actual neo registration',reg(2,102,102,b'\x30')==1)
check('actual pcom reply',reg(1,101,0,b'\x30\x31')==1)
check('original neo acknowledgement32',reg(2,102,0,b'\x30\x32')==1)
check('actual c9 registration',reg(1,101,101,b'\xc9')==1 and value(0)==2 and call('Usable')==0)
check('registration not hardware init',call('Observe',1,1)==0 and call('Usable')==0)
for bit in (2,4,8,16,32,64,128,256):
 check('missing actual dependency '+str(bit),call('Observe',1,511^bit)==0 and call('Usable')==0)
check('unknown dependency flag',call('Observe',1,1023)==3)
check('wrong epoch dependency',call('Observe',2,511)==8)
check('all actual dependencies',call('Observe',1,511)==0 and call('Usable')==1)
check('duplicate registration rejected',reg(1,101,101,b'\xc9')==8)
for n in range(0,65):
 if n==24:continue
 ready();data(bytes(n));check('exact nondial length '+str(n),call('Request',1,9,0x41425431,n)==3 and value(5)==0)
for op,a in ((0,1),(1,1),(6,15),(6,17),(6,22),(6,111),(6,179),(6,204),(7,5),(7,1<<27),(8,1),(9,1),(10,1),(11,1),(12,ord('A')),(12,0x12a),(13,2),(14,2),(15,0),(16,0),(0xffffffff,0)):
 ready();check('invalid operation/argument '+str((op,a)),request(op,a)==3 and value(5)==0)
for idx,v in ((0,0),(1,2),(2,64),(3,0)):
 ready();words=[0x41425431,1,24,1,1,0];words[idx]=v;check('header mismatch '+str((idx,v)),request(header=struct.pack('<6I',*words)) in (3,8))
for op,a in ((0,0),(1,0),(2,0),(3,0),(4,0),(5,0),(6,0),(6,18),(6,21),(6,100),(6,110),(6,116),(6,200),(6,203),(7,0xffffff<<3|4),(8,0),(9,0),(10,0),(11,0),(12,ord('*')),(12,ord('#')),(12,ord('0')),(13,0),(13,1),(14,0),(14,1)):
 ready();check('accepted envelope '+str((op,a)),request(op,a)==1 and value(5)==1 and value(4)==1)
 check('one pending request '+str((op,a)),request(op,a,2)==4)
 response=0x40000001 if op in (0,6) else 1
 check('owner response is accepted/queried not action-confirmed '+str((op,a)),call('Response',1,103,1,response)==(0 if op in (0,6) else 5) and value(4)!=6)
 check('monotonic replay suppression '+str((op,a)),request(op,a)==8)
ready();check('copied inline dial',request(15,0x123456<<3|2,number=b'+1234567'+bytes(32))==1 and value(9)==ord('+'));data(bytes(64));check('caller buffer independent',value(9)==ord('+'))
for number in (bytes(40),b'12'+bytes(38),b'+12'+bytes(37),b'A123'+bytes(36),b'123\x00x'+bytes(35),b'1'*33+bytes(7),b'1'*40):
 ready();check('reject malformed inline dial '+str(number),request(15,0,number=number)==3)
ready();check('wrong dialect for dial',request(15,0,number=b'123'+bytes(37),tag=0x41425431)==3)
ready();request();check('response epoch rejected',call('Response',2,103,1,1)==8);check('response window rejected',call('Response',1,102,1,1)==8);check('response sequence rejected',call('Response',1,103,2,1)==8)
for invalid in (0,10,0x40000001,0xffffffff):check('invalid action return '+str(invalid),call('Response',1,103,1,invalid)==3 and value(5)==1)
call('Tick',2100);check('pending deadline unknown',value(0)==4 and value(4)==7 and value(5)==0 and call('Usable')==0);check('late success cannot resolve unknown',call('Response',1,103,1,1)==8);check('no automatic retry',request(seq=2)==2);check('unknown pair cannot relaunch',call('Begin',2,9)==4)
ready();call('Observe',1,0);check('actual process exit revokes',value(0)==4 and call('Usable')==0)
for bits in (0,1,511):
 call('Reset');call('Begin',1,9);call('Observe',1,bits);call('Tick',8100);check('no endpoints/registration cannot time out ready '+str(bits),value(0)==4 and call('Usable')==0)
ready();call('Stop');check('stop revokes before close',value(0)==5 and call('Usable')==0)
for args in ((0,1,1),(1,0,1),(1,1,0),(2,1,1),(1,2,1),(1,1,2)):
 check('all terminal cleanup proofs required '+str(args),call('Drained',*args)==4 and value(0)==5)
check('terminal closed',call('Drained',1,1,1)==0 and value(0)==6);check('epoch cannot replay after close',call('Begin',1,9)==8);check('new exact owned pair epoch',call('Begin',2,10)==1 and value(2)==0 and call('Usable')==0)
ready();call('Now',0xffffff00);check('request across tick wrap',request()==1);call('Tick',0x6cf);check('before wrapped deadline pending',value(5)==1);call('Tick',0x6d0);check('wrapped deadline unknown',value(5)==0 and value(4)==7)
ready();check('explicit dependency loss demotes service',call('Observe',1,511^128)==0 and value(0)==2 and call('Usable')==0);check('request denied after dependency loss',request()==2)
ready();request();call('Stop');check('stop cancels local pending without success',value(5)==0 and value(4)==7 and call('Response',1,103,1,1)==8)
# Execute original ARM rather than copying decompiler logic into the tests.
def image(name):
 path=ROOT/'My Device/DiskA/application/BT'/name;pe=pefile.PE(str(path));mapped=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
 u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(base,(len(mapped)+4095)&~4095);u.mem_write(base,mapped);u.mem_map(0x700000,0x20000);return path,u
pcom,p=image('HGaPcomH.exe');neo,b=image('btNeoP.exe');sent=[];queued=[]
def word(u,address):return struct.unpack('<I',u.mem_read(address,4))[0]
def put(u,address,v):u.mem_write(address,struct.pack('<I',v))
def phook(u,address,size,unused):
 args=[u.reg_read(r) for r in regs]
 if address==0x17298:
  target,msg,wp,copy=args;tag,n,ptr=struct.unpack('<3I',u.mem_read(copy,12));sent.append({'target':target,'tag':tag,'data':bytes(u.mem_read(ptr,n)).hex()});u.reg_write(UC_ARM_REG_R0,1)
 elif address==0x17640:u.reg_write(UC_ARM_REG_R0,0)
 elif address in (0x1222c,0x17278,0x170a8,0x17098,0x172e8,0x175c8):u.reg_write(UC_ARM_REG_R0,1)
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
p.hook_add(UC_HOOK_CODE,phook)
p.mem_write(0x700000,bytes(0x1000));put(p,0x700008,901);put(p,0x700018,101);put(p,0x700050,21);p.mem_write(0x70e000,struct.pack('<3I',102,1,0x70e100));p.mem_write(0x70e100,b'\x30')
invoke(p,0x12538,0x700000,0x70e000)
check('original pcom reply30 31',sent[0]=={'target':102,'tag':0,'data':'3031'},True)
check('original opaque4 snapshot is not readiness',sent[1]=={'target':102,'tag':0,'data':'00000000'},True)
check('original c9 carries pcom window',sent[2]=={'target':901,'tag':101,'data':'c9'},True)
check('original pcom registration stage1',word(p,0x700028)==1,True)
traces.append({'function':'HGaPcom12538','sent':sent.copy(),'scope':'GPIO, critical section, priority, timer and security-cookie boundaries stubbed; no actual reset readiness inferred'})
def bhook(u,address,size,unused):
 args=[u.reg_read(r) for r in regs]
 if address==0x5c640:u.mem_write(args[0],bytes([args[1]&255])*args[2])
 elif address==0x90250:
  record=args[2];n=word(u,record+0x208);queued.append(bytes(u.mem_read(record+4,n)).hex())
 elif address==0x5c72c:pass
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
b.hook_add(UC_HOOK_CODE,bhook);put(b,0xb5e70,0x700000);b.mem_write(0x70e100,b'\x30\x31');invoke(b,0x90338,0x70e100,2,0)
check('original neo returns30 32 not30 31',queued==['3032'],True);traces.append({'function':'btNeo90338','queued':queued.copy(),'scope':'Actual classifier; allocator queue insertion replaced by capture boundary'})
p.mem_write(0x70e000,struct.pack('<3I',0,2,0x70e100));p.mem_write(0x70e100,b'\x30\x32');invoke(p,0x12538,0x700000,0x70e000);check('original32 does not advance pcom stage2',word(p,0x700028)==1,True)
p.mem_write(0x70e100,b'\x30\x31');invoke(p,0x12538,0x700000,0x70e000);check('original31 comparison advances pcom stage2',word(p,0x700028)==2,True)
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
refs=[pcom,neo,ROOT/'analysis/prototypes/bt-owner-bridge/protocol.h',ROOT/'analysis/prototypes/bt-owner-bridge/owner.c',ROOT/'analysis/bluetooth-re/STANDALONE-REUSE.md']
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'originalARMCaseCount':len(original_cases),'originalARMCases':original_cases,'originalRegistrationTraces':traces,'producerScriptSHA256':sha(Path(__file__)),'sourceFilesSHA256':{str(path.relative_to(HERE)):sha(path) for path in (HERE/'runtime/bluetooth-host.c',HERE/'runtime/bluetooth-host.h',HERE/'runtime/protocol.h')},'originalSourceFilesSHA256':{str(path.relative_to(ROOT)):sha(path) for path in refs},'controllerIntegrated':False,'nativeLifecycleTested':False,'physicalHardwareTested':False,'scope':'Pure single-owner lifecycle and pointer-free AB envelope validation; actual original ARM registration byte comparison. OS identity/code-hash authentication and dependency observations must come from a future trusted CE adapter; no process launched, no owner exception, no module/phone/audio readiness claimed.'}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';OUT.mkdir(exist_ok=True);(OUT/'bluetooth-host-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases),'originalARMCaseCount':len(original_cases)}))
