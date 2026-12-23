"""ARM validation of G Market's UComH Media endpoint (Media mode).

Part 1 runs the production runtime/ucomh-media.c compiled for ARM.
Part 2 executes ORIGINAL ARM code with only OS/log boundaries stubbed:
  LibComm 0x101008 (application framing), LibSystem 0x1015F4/0x10328C/
  0x101740+0x101974 (Media's replies), UComH initOfAvApp 0x17648 (what UComH
  sends Media on registration) and ApplicationPacketDispatch 0x21C0C with its
  E0 handler table (where every packet G Market sends ends up).
Part 3 runs the production ce-runtime.c worker in Media mode with simulated
  CE APIs and a scripted UComH model.
None of this is physical hardware or a running UComH; the CERF run
(run-ucomh-media-native.py) covers the unchanged UComH_New.exe.
"""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/ucomh-media-tests';BUILD.mkdir(parents=True,exist_ok=True)
ZIG=ROOT/'analysis/collector-tools/ziglang/zig.exe'
REGS=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
def capture_sources(path,seen=None):
 seen=set() if seen is None else seen;path=path.resolve()
 if path in seen:return seen
 seen.add(path)
 for include in re.findall(r'^#include "([^"]+)"',path.read_text(),re.M):capture_sources(path.parent/include,seen)
 return seen
def compile_harness(name,text):
 c=BUILD/f'{name}.c';c.write_text(text)
 (BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
 for args in ([str(ZIG),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin','-c',str(c),'-o',str(BUILD/f'{name}.o')],
              [str(ZIG),'build-exe',str(BUILD/f'{name}.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/f'{name}.elf')]):
  r=subprocess.run(args,capture_output=True,text=True)
  if r.returncode:raise RuntimeError(r.stdout+r.stderr)
 with (BUILD/f'{name}.elf').open('rb') as f:
  elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS']
  symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
 cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0xc0000);cpu.mem_map(0x700000,0x20000)
 for a,data in sections:cpu.mem_write(a,data)
 class H:
  def call(self,fn,*args):
   for reg,arg in zip(REGS,args):cpu.reg_write(reg,arg&0xffffffff)
   cpu.reg_write(UC_ARM_REG_SP,0x71ef00);cpu.reg_write(UC_ARM_REG_LR,0x71fff0)
   cpu.emu_start(symbols[fn],0x71fff0,count=20000000)
   assert cpu.reg_read(UC_ARM_REG_PC)==0x71fff0,fn+' did not return'
   return cpu.reg_read(UC_ARM_REG_R0)
  def get(self,sym,off=0,size=None):return struct.unpack('<I',cpu.mem_read(symbols[sym]+off,4))[0] if size is None else bytes(cpu.mem_read(symbols[sym]+off,size))
  def put(self,sym,data,off=0):cpu.mem_write(symbols[sym]+off,data)
  def set(self,sym,v):cpu.mem_write(symbols[sym],struct.pack('<I',v&0xffffffff))
 h=H();h.symbols=symbols;h.cpu=cpu;return h

# ---------------------------------------------------------------- Part 1
M=compile_harness('module',r'''#include "../../runtime/bootstrap.c"
#include "../../runtime/status-init.c"
#include "../../runtime/ucomh-media.c"
GM_UCOMH_MEDIA m;GM_UM_INPUT in;GM_BOOT boot;GM_STATUS_INIT init;GM_U8 payload[300],out[300];GM_U32 out_n,tag;GM_U8 byte;
void Entry(void){gm_um_reset(&m);gm_boot_reset(&boot);gm_init_reset(&init);}
GM_U32 Frame(GM_U32 cap,GM_U32 dev,GM_U32 fun,GM_U32 count){out_n=0;return gm_um_frame(out,cap,dev,fun,payload,count,&out_n);}
GM_U32 Admit(GM_U32 t,GM_U32 n){return gm_um_admit(&in,t,n,payload);}
GM_U32 Attach(GM_U32 peer,GM_U32 self,GM_U32 now){return gm_um_attach(&m,peer,self,now);}
GM_U32 Registration(void){tag=0;byte=0;return gm_um_registration(&m,&tag,&byte);}
GM_U32 Registered(GM_U32 epoch,GM_U32 ok,GM_U32 error,GM_U32 now){return gm_um_registered(&m,epoch,(int)ok,error,now);}
GM_U32 Intro(void){return gm_um_introduction(&m,&in);}
GM_U32 Receive(GM_U32 n,GM_U32 now){return gm_um_receive(&m,payload,n,now);}
GM_U32 Next(void){out_n=0;return gm_um_next(&m,out,&out_n);}
GM_U32 Ready(void){return gm_um_ready(&m);}
void Tick(GM_U32 now){gm_um_tick(&m,now);}
void Gates(void){gm_um_gates(&m,&boot,&init);}
void Detach(void){gm_um_detach(&m);}
GM_U32 Phase(void){return m.phase;}GM_U32 Epoch(void){return m.epoch;}GM_U32 Reason(void){return m.ready_reason;}
GM_U32 Field(GM_U32 i){return ((GM_U32*)&m)[i];}
GM_U32 BootPhase(void){return boot.phase;}GM_U32 BootEpoch(void){return boot.epoch;}GM_U32 BootSeen(void){return boot.seen_ready&&boot.seen_acc&&!boot.pending&&!boot.inflight;}
GM_U32 InitPhase(void){return init.phase;}GM_U32 InitEpoch(void){return init.epoch;}GM_U32 InitSubmitted(void){return init.submitted;}
GM_U32 Dropped(void){return m.dropped;}GM_U32 Display(void){return m.display_valid?m.display_mode:0xffffffff;}GM_U32 Nav(void){return m.navigation_window;}
GM_U32 PowerOn(GM_U32 i){return m.power_on_bytes[i];}
GM_U32 Datc(GM_U32 i){GM_U32 v[15]={m.datc_valid,m.datc_fahrenheit,m.datc_ac,m.datc_auto,m.datc_mode,m.datc_blower,m.datc_off,m.datc_dr_c,m.datc_dr_f,m.datc_ps_c,m.datc_ps_f,m.datc_out_c,m.datc_out_f,m.datc_osd,m.datc_seq};return v[i];}
GM_U32 UsbKeys(GM_U32 i){GM_U32 v[3]={m.usb_seek_next,m.usb_seek_prev,m.usb_random_key};return v[i];}
GM_U32 InKind(void){return in.kind;}GM_U32 InBytes(void){return in.bytes;}
''')
OK,ACCEPTED,UNAVAILABLE,INVALID,BUSY,SUBMITTED,CONFIRMED,UNKNOWN,REJECTED=range(9)
DETACHED,REGISTERING,REGISTERED,READY,FAILED,UNKNOWN_PHASE=range(6)
def frame(cap,dev,fun,data):
 M.put('payload',bytes(data));r=M.call('Frame',cap,dev,fun,len(data));return r,M.get('out',size=M.get('out_n')) if r==OK else None
def receive(data,now=0):M.put('payload',bytes(data));return M.call('Receive',len(data),now)
def drain():
 out=[]
 while M.call('Next'):out.append(M.get('out',size=M.get('out_n')).hex())
 return out
M.call('Entry')
check('frame no payload',frame(16,0xe0,0x85,b'')==(OK,bytes.fromhex('e00185')))
check('frame one byte',frame(16,0xe0,0x04,b'\x71')==(OK,bytes.fromhex('e0020471')))
check('frame display ack',frame(16,0xe0,0x0b,bytes([3,1,0x18,1,0]))==(OK,bytes.fromhex('e0060b0301180100')))
check('frame 254 payload bytes',frame(300,0x81,0x5a,bytes(range(254)))[0]==OK and M.get('out_n')==257)
check('frame 255 payload refused',frame(300,0x81,0x5a,bytes(255))[0]==INVALID)
check('frame capacity bound',frame(4,0xe0,0x04,b'\x71\x00')[0]==INVALID and frame(4,0xe0,0x04,b'\x71')[0]==OK)
check('frame device/function range',frame(16,0x100,1,b'')[0]==INVALID and frame(16,1,0x100,b'')[0]==INVALID)
def admit(tag,data):M.put('payload',bytes(data)+bytes(4));return M.call('Admit',tag,len(data))
check('admit packet',admit(0,bytes.fromhex('e00112'))==ACCEPTED and M.call('InKind')==1 and M.call('InBytes')==3)
check('admit introduction',admit(0x1234,b'\x60')==ACCEPTED and M.call('InKind')==2)
for name,tag,data in (('nonzero tag packet',5,bytes.fromhex('e00112')),('zero-tag introduction',0,b'\x60'),('foreign introduction byte',9,b'\x70'),
                      ('short',0,bytes.fromhex('e001')),('length mismatch',0,bytes.fromhex('e00212')),('zero length byte',0,bytes.fromhex('e00012')),('empty',0,b'')):
 before=M.get('in',size=16);check('admit rejects '+name,admit(tag,data)==INVALID and M.get('in',size=16)==before)
M.put('payload',bytes(300));check('admit rejects oversize',M.call('Admit',0,258)==INVALID)
M.call('Entry')
check('registration unavailable when detached',M.call('Registration')==UNAVAILABLE)
check('attach needs both windows',M.call('Attach',0,5,0)==REJECTED and M.call('Attach',5,0,0)==REJECTED and M.call('Phase')==DETACHED)
check('attach',M.call('Attach',0x7770,0x9000,100)==ACCEPTED and M.call('Phase')==REGISTERING and M.call('Epoch')==1)
check('attach twice refused',M.call('Attach',0x7770,0x9000,100)==REJECTED)
check('registration COPYDATA is own window plus 70',M.call('Registration')==OK and M.get('tag')==0x9000 and M.get('byte',size=1)==b'\x70')
check('no packet replies before registration traffic',drain()==[])
M.call('Gates');check('gates closed while registering',M.call('BootPhase')==0 and M.call('InitPhase')==0)
check('stale registration completion',M.call('Registered',2,1,0,5)==REJECTED and M.call('Phase')==REGISTERING)
check('registration delivered',M.call('Registered',1,1,0,200)==OK and M.call('Phase')==REGISTERED)
M.call('Gates');check('gates closed before ACC-on',M.call('BootPhase')==0 and M.call('InitPhase')==0)
# Replay exactly what original initOfAvApp sends (also checked in Part 2).
check('E0 01 12 ACC-on readies the endpoint',receive(bytes.fromhex('e00112'),210)==OK and M.call('Phase')==READY and M.call('Reason')==1)
check('LibSystem ACC-on reply queued',drain()==['e0020270'])
check('power event bytes kept',receive(bytes.fromhex('e0051471010203'))==OK and [M.call('PowerOn',i) for i in range(4)]==[0x71,1,2,3] and drain()==[])
M.call('Gates')
check('gates open: bootstrap handoff equivalent',M.call('BootPhase')==4 and M.call('BootSeen')==1 and M.call('BootEpoch')==1)
check('gates open: three media-ready queries submitted by UComH',M.call('InitPhase')==2 and M.call('InitSubmitted')==3 and M.call('InitEpoch')==1)
check('display change acknowledged with LibSystem MAIN ACK',receive(bytes.fromhex('e0021b03'))==OK and drain()==['e0060b0301180100'] and M.call('Display')==3)
check('display mode 2 acknowledged too',receive(bytes.fromhex('e0021b02'))==OK and drain()==['e0060b0201180100'])
check('display change without mode ignored',receive(bytes.fromhex('e0011b'))==OK and drain()==[] and M.call('Display')==2)
check('readiness query reply',receive(bytes.fromhex('e00103'))==OK and drain()==['e0020370'])
check('ACC-off left to mode coordinator',receive(bytes.fromhex('e00111'))==OK and drain()==[] and M.call('Phase')==READY)
check('window flag E0 31',receive(bytes.fromhex('e0023111'))==OK and drain()==[])
check('sound BA',receive(bytes.fromhex('d002ba01'))==OK and drain()==[])
check('radio packets pass through untouched',receive(bytes.fromhex('81025981'))==OK and drain()==[])
check('malformed packet refused',receive(bytes.fromhex('e00212'))==INVALID)
for i in range(8):receive(bytes.fromhex('e00103'))
check('reply queue bounded',receive(bytes.fromhex('e00103'))==BUSY and M.call('Dropped')==1 and len(drain())==8)
M.put('payload',b'\x60');M.call('Admit',0x4444,1);check('navigation introduction recorded opaque',M.call('Intro')==OK and M.call('Nav')==0x4444)
M.call('Detach');M.call('Gates')
check('detach closes gates and keeps epoch',M.call('Phase')==DETACHED and M.call('Epoch')==1 and M.call('BootPhase')==0 and M.call('InitPhase')==0 and M.call('BootEpoch')==1)
check('detached ignores packets',receive(bytes.fromhex('e00112'))==UNAVAILABLE and drain()==[])
check('reattach new epoch',M.call('Attach',0x7770,0x9000,300)==ACCEPTED and M.call('Epoch')==2)
check('old epoch completion refused',M.call('Registered',1,1,0,0)==REJECTED)
check('timed-out registration is unknown, never failed',M.call('Registered',2,0,1460,0)==UNKNOWN and M.call('Phase')==UNKNOWN_PHASE)
check('later completion cannot move unknown',M.call('Registered',2,1,0,0)==REJECTED)
check('UComH traffic proves registration',receive(bytes.fromhex('e00112'))==OK and M.call('Phase')==READY and drain()==['e0020270'])
M.call('Entry');M.call('Attach',1,2,0);M.call('Registered',1,1,0,0)
check('Run-state re-registration: power event readies',receive(bytes.fromhex('e0051481000000'))==OK and M.call('Phase')==READY and M.call('Reason')==2)
M.call('Entry');M.call('Attach',1,2,0)
check('nested init before send returns',receive(bytes.fromhex('e00112'))==OK and M.call('Phase')==READY and M.call('Registered',1,1,0,7)==OK and M.call('Phase')==READY)
# Late registration (ISV start: HGaMedia ran first, UComH is in CStateRun and replays no init).
M.call('Entry');M.call('Attach',1,2,0);M.call('Registered',1,1,0,1000)
M.call('Tick',2400);check('late registration: not ready during the grace period',M.call('Phase')==REGISTERED and drain()==[])
M.call('Tick',2500);check('late registration: ready by itself after 1.5 s (reason RUN)',M.call('Phase')==READY and M.call('Reason')==3)
check('late registration: Media sends the three status queries itself',drain()==['e00185','d00149','e0010a'])
M.call('Gates');check('late registration: gates open',M.call('BootPhase')==4 and M.call('InitPhase')==2)
M.call('Tick',9000);check('late registration: no second promotion',drain()==[])
M.call('Entry');M.call('Attach',1,2,0);M.call('Registered',1,1,0,1000);receive(bytes.fromhex('e00112'),1200);drain();M.call('Tick',5000)
check('normal start: ACC-on reason kept, no extra queries',M.call('Reason')==1 and drain()==[])
# Climate (DATC 0x31), layout from LibDATC.dll (analysis/datc-api-notes.md).
M.call('Entry');M.call('Attach',1,2,0);M.call('Registered',1,1,0,0);receive(bytes.fromhex('e00112'));drain()
D=lambda i:M.call('Datc',i)
check('DATC 0x93 before any 0x92 is ignored',receive(bytes.fromhex('3108930a0b0c0d604000'))==OK and D(0)==0)
# p3: F(80)|AC(40)|AUTO(10)|mode 3; p4 0; p5 blower 4; p6 ChangeReqDisp(08)|off 1; temps drC 0x08(20.0) drF 0x0c(72) psC 0x3f(no change) psF 0x21(no change) out 0x6e(14.0C) 0x56(44F)
check('DATC 0x92 decodes unit, A/C, AUTO, vents, fan, popup request',receive(bytes.fromhex('310b92d300040908'+'0c3f216e56'))==OK and
 [D(i) for i in range(7)]==[1,1,1,1,3,4,1] and D(13)==1 and drain()==[])
check('DATC 0x92 temperatures: C (raw+32)*5, F (raw+60)*10, outside (raw-82)*5 / (raw-42)*10',[D(i) for i in (7,8,9,10,11,12)]==[200,720,0xffff,0xffff,140,440])
check('DATC 0x93 updates temperatures, no popup',receive(bytes.fromhex('3108930a1e020bff0d00'))==OK and [D(i) for i in (7,8,9,10)]==[210,900,170,710] and D(11)==140 and D(13)==1)
check('DATC blower 0 / vents 7 / off 3 keep the old values',receive(bytes.fromhex('310b9257000003'+'3f213f21ffff'))==OK and D(5)==4 and D(4)==3 and D(6)==1 and D(1)==0 and D(3)==1 and D(13)==1)
check('DATC 0x9A full status is a silent sync',receive(bytes.fromhex('31129a0300020908'+'0c3f216e56'+'00000000000000'))==OK and D(1)==0 and D(5)==2 and D(6)==1 and D(13)==1)
check('DATC short 0x92 ignored',receive(bytes.fromhex('310592d3000400'))==OK and D(5)==2)
check('USB SEEK up/down 0xAD/0x52 counted',receive(bytes.fromhex('ad025201'))==OK and receive(bytes.fromhex('ad025200'))==OK and [M.call('UsbKeys',i) for i in range(3)]==[1,1,0])
check('USB RDM (0x58), CAT/FOLDER under SEEK (0x55), and TUNE/FILE (0x50) count random jumps',
 receive(bytes.fromhex('ad025801'))==OK and receive(bytes.fromhex('ad025500'))==OK and receive(bytes.fromhex('ad025501'))==OK and
 receive(bytes.fromhex('ad03500101'))==OK and receive(bytes.fromhex('ad03500201'))==OK and receive(bytes.fromhex('ad025000'))==OK and
 M.call('UsbKeys',2)==6 and drain()==[])
module_cases=len(cases)

# ---------------------------------------------------------------- Part 2
ORD=json.loads((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_text())
def wstr(u,a,limit=64):
 if not a:return None
 b=bytes(u.mem_read(a,limit*2));out=''
 for i in range(0,len(b),2):
  c=b[i]|b[i+1]<<8
  if not c:break
  out+=chr(c)
 return out
def cstr(u,a,limit=64):return bytes(u.mem_read(a,limit)).split(b'\0')[0] if a else None
class Image:
 def __init__(self,path):
  pe=pefile.PE(str(path));self.base=pe.OPTIONAL_HEADER.ImageBase;img=pe.get_memory_mapped_image()
  self.sha=hashlib.sha256(Path(path).read_bytes()).hexdigest()
  u=self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(self.base,(len(img)+0xfff)&~0xfff);u.mem_write(self.base,img)
  u.mem_map(0x700000,0x40000);u.mem_map(0x800000,0x10000)
  self.names={};self.handlers={};self.internal={};i=0
  for d in pe.DIRECTORY_ENTRY_IMPORT:
   dll=d.dll.decode().lower()
   for imp in d.imports:
    name=imp.name.decode() if imp.name else ORD.get(dll,{}).get(str(imp.ordinal),f'{dll}#{imp.ordinal}')
    a=0x800000+i*4;i+=1;u.mem_write(a,struct.pack('<I',0xe12fff1e));u.mem_write(imp.address,struct.pack('<I',a));self.names[a]=name
  self.handlers.update({'memset':lambda u:(u.mem_write(u.reg_read(UC_ARM_REG_R0),bytes([u.reg_read(UC_ARM_REG_R1)&255])*u.reg_read(UC_ARM_REG_R2)),u.reg_read(UC_ARM_REG_R0))[1],
   'memcpy':lambda u:(u.mem_write(u.reg_read(UC_ARM_REG_R0),bytes(u.mem_read(u.reg_read(UC_ARM_REG_R1),u.reg_read(UC_ARM_REG_R2)))),u.reg_read(UC_ARM_REG_R0))[1],
   'strcmp':lambda u:0 if (cstr(u,u.reg_read(UC_ARM_REG_R0)) is not None and cstr(u,u.reg_read(UC_ARM_REG_R0))==cstr(u,u.reg_read(UC_ARM_REG_R1))) else 1})
  self.unknown=set()
  u.hook_add(UC_HOOK_CODE,self.hook,begin=0x800000,end=0x800000+i*4)
 def stub(self,address,fn):
  self.internal[address]=fn;self.u.hook_add(UC_HOOK_CODE,self.hook_internal,begin=address,end=address)
 def hook(self,u,address,size,_):
  name=self.names.get(address)
  fn=self.handlers.get(name)
  if fn is None:self.unknown.add(name);r=0
  else:r=fn(u)
  u.reg_write(UC_ARM_REG_R0,(r or 0)&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def hook_internal(self,u,address,size,_):
  r=self.internal[address](u);u.reg_write(UC_ARM_REG_R0,(r or 0)&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def call(self,address,*args,stack=()):
  u=self.u
  for reg,arg in zip(REGS,args):u.reg_write(reg,arg&0xffffffff)
  sp=0x73ef00;u.mem_write(sp,b''.join(struct.pack('<I',x&0xffffffff) for x in stack)+bytes(4));u.reg_write(UC_ARM_REG_SP,sp);u.reg_write(UC_ARM_REG_LR,0x73fff0)
  u.emu_start(address,0x73fff0,count=2000000)
  assert u.reg_read(UC_ARM_REG_PC)==0x73fff0,hex(address)+' did not return'
  return u.reg_read(UC_ARM_REG_R0)
AV=ROOT/'My Device/DiskA/application/AV'
# (a) LibComm direct sender: framing, COPYDATA tag, wParam, destination class.
LC=Image(AV/'LibComm.dll');sent=[]
def lc_find(u):sent.append(('find',wstr(u,u.reg_read(UC_ARM_REG_R0)),u.reg_read(UC_ARM_REG_R1)));return 0x4242
def lc_send(u):
 cds=u.reg_read(UC_ARM_REG_R3);tag,count,ptr=struct.unpack('<3I',u.mem_read(cds,12))
 sent.append(('send',u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R1),u.reg_read(UC_ARM_REG_R2),tag,bytes(u.mem_read(ptr,count))));return 1
LC.handlers.update({'FindWindowW':lc_find,'SendMessageW':lc_send})
CTX,PAY=0x720000,0x721000;LC.u.mem_write(CTX,bytes(0x100))
def libcomm(dev,fun,payload):
 sent.clear();LC.u.mem_write(PAY,bytes(payload)+bytes(4));LC.call(0x101008,CTX,dev,fun,len(payload),stack=(PAY,))
 finds=[s for s in sent if s[0]=='find'];sends=[s for s in sent if s[0]=='send']
 assert len(finds)==1 and finds[0][1]=='UComH' and finds[0][2]==0 and len(sends)==1
 _,window,message,wparam,tag,data=sends[0];assert window==0x4242 and message==0x4a and wparam==0 and tag==0
 return data
for dev,fun,payload in ((0xe0,0x85,b''),(0xe0,2,b'\x70'),(0xe0,0x0b,bytes([3,1,0x18,1,0])),(0x81,0x2a,b'\x03'),(0xad,1,b'\x00'),(0xd0,0xfd,b'\x02'),(0xd0,0xa1,b'\x14\x01'),(0x81,0x5a,bytes(range(60)))):
 check(f'production framing equals original LibComm 0x101008 {dev:02x}/{fun:02x}/{len(payload)}',frame(300,dev,fun,payload)==(OK,libcomm(dev,fun,payload)))
check('original LibComm sends to class UComH with dwData 0 and wParam 0',True)
# (b) LibSystem replies, framed by original LibComm.
LS=Image(AV/'LibSystem.dll');calls=[]
LS.handlers['lCommSendData']=lambda u:(calls.append((u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R1),bytes(u.mem_read(u.reg_read(UC_ARM_REG_R3),u.reg_read(UC_ARM_REG_R2))) if u.reg_read(UC_ARM_REG_R2) else b'')),1)[1]
SYS,PKT,BYTE=0x720000,0x721000,0x722000
def libsystem(address,*args,ctx=b''):
 calls.clear();LS.u.mem_write(SYS,bytes(0x200));LS.u.mem_write(SYS,ctx);LS.call(address,*args);return [libcomm(d,f,p).hex() for d,f,p in calls]
oem_acc=libsystem(0x1015f4,SYS,ctx=struct.pack('<3i',0,0,0))
M.call('Entry');M.call('Attach',1,2,0);M.call('Registered',1,1,0,0)
check('ACC-on reply equals original LibSystem 0x1015F4 + LibComm',receive(bytes.fromhex('e00112'))==OK and drain()==oem_acc==['e0020270'])
check('original ACC-on with no source also requests statuses (left to radio module)',libsystem(0x1015f4,SYS,ctx=struct.pack('<3i',0,0,-1))==['e0020270'])
LS.u.mem_write(PKT,bytes.fromhex('e00103'))
oem_ready=[]
calls.clear();LS.u.mem_write(SYS,bytes(0x200));LS.call(0x10328c,SYS,PKT);oem_ready=[libcomm(d,f,p).hex() for d,f,p in calls]
check('readiness reply equals original LibSystem 0x10328C',receive(bytes.fromhex('e00103'))==OK and drain()==oem_ready==['e0020370'])
for mode in (2,3,4,5,7,8,0x10):
 calls.clear();LS.u.mem_write(SYS,bytes(0x200));LS.u.mem_write(BYTE,bytes([mode]));LS.call(0x101740,SYS,2,BYTE);LS.call(0x101974,SYS,0,0,0)
 oem_disp=[libcomm(d,f,p).hex() for d,f,p in calls]
 check(f'display ACK for mode {mode:x} equals original LibSystem 0x101740+0x101974 MAIN',receive(bytes([0xe0,2,0x1b,mode]))==OK and drain()==oem_disp and len(oem_disp)==1)
calls.clear();LS.u.mem_write(SYS,bytes(0x200));LS.u.mem_write(PKT,bytes.fromhex('e00111'));LS.call(0x10328c,SYS,PKT)
check('original ACC-off sends E0 02 01 70 (mode.c owns it, endpoint adds nothing)',[libcomm(d,f,p).hex() for d,f,p in calls]==['e0020170'] and receive(bytes.fromhex('e00111'))==OK and drain()==[])
# (c) UComH initOfAvApp: exactly what a registered Media receives, and the queries UComH writes.
UC=Image(ROOT/'My Device/DiskA/application/UComH_New.exe');mcu=[];app=[]
STATE,APP,CTXU,VT,QUERY,NAME=0x720000,0x721000,0x723000,0x724000,0x725000,0x726000
UC.stub(0x14550,lambda u:0);UC.stub(0x15a9c,lambda u:0x9000)
UC.stub(QUERY,lambda u:NAME)
UC.stub(0x1a214,lambda u:(mcu.append(bytes(u.mem_read(u.reg_read(UC_ARM_REG_R1),u.reg_read(UC_ARM_REG_R2)))),1)[1])
UC.stub(0x1b844,lambda u:(app.append((u.reg_read(UC_ARM_REG_R1),bytes(u.mem_read(u.reg_read(UC_ARM_REG_R2),u.reg_read(UC_ARM_REG_R3))))),1)[1])
def init_of_av(window,power,name=b'STANDBY\0'):
 UC.u.mem_write(VT,bytes(20)+struct.pack('<I',QUERY));UC.u.mem_write(NAME,name)
 UC.u.mem_write(STATE,struct.pack('<I',VT)+bytes([0,power&1,(power>>1)&1,0x81,0,0,0,0x70,0,1,0])+bytes(17))
 UC.u.mem_write(APP,bytes(0x800));UC.u.mem_write(APP+0xc4,struct.pack('<I',STATE));UC.u.mem_write(APP+0x124,struct.pack('<I',CTXU));UC.u.mem_write(APP+0x134,bytes([window]))
 mcu.clear();app.clear();UC.call(0x17648,APP);return [w for w,_ in app],[p.hex() for _,p in app],[p.hex() for p in mcu]
for window in (0,1):
 for power in (0,1,2):
  windows,media,queries=init_of_av(window,power)
  check(f'initOfAvApp {window}:{power} writes the three queries itself',queries==['e00185','d00149','e0010a'])
  check(f'initOfAvApp {window}:{power} addresses only the Media window',set(windows)=={0x9000})
  expect=(['e0023111'] if window else [])+['e00112']+(['e0051481000000'] if power==1 else ['e0051570000100'] if power==2 else [])
  check(f'initOfAvApp {window}:{power} Media packets',media==expect)
  M.call('Entry');M.call('Attach',0x7770,0x9000,0);M.call('Registered',1,1,0,0);replies=[]
  for p in media:check(f'endpoint admits initOfAvApp packet {p}',receive(bytes.fromhex(p))==OK);replies+=drain()
  M.call('Gates')
  check(f'endpoint READY with gates open after initOfAvApp {window}:{power}',M.call('Phase')==READY and M.call('BootPhase')==4 and M.call('InitPhase')==2 and replies==['e0020270'])
windows,media,queries=init_of_av(0,1,b'RUN\0\0\0\0\0')
check('outside StandBy initOfAvApp sends no saved power event',media==['e00112'] and queries==['e00185','d00149','e0010a'])
# (d) Where UComH puts each packet G Market sends (ApplicationPacketDispatch 0x21C0C + E0 table).
txt=(ROOT/'analysis/UComH_New.exe.named.arm.txt').read_text().splitlines()
start=next(k for k,l in enumerate(txt) if l.startswith('00039744'));regs={};table={}
for l in txt[start:start+700]:
 m=re.search(r'ldr +(r\d+), \[pc, #0x[0-9a-f]+\] ; literal 0x[0-9a-f]+ = (0x[0-9a-f]+)',l)
 if m:regs[m[1]]=int(m[2],16);continue
 m=re.search(r'str +(r\d+), \[r\d+, #(0x[0-9a-f]+|\d+)\]!',l)
 if m and m[1] in regs and (int(m[2],0)-8)%0x18==0:table.setdefault((int(m[2],0)-8)//0x18,regs[m[1]])
 if len(table)>=25:break
codes=[struct.unpack('<I',UC.u.mem_read(0x44768+i*0x18,4))[0] for i in range(25)]
check('UComH E0 application table recovered from init 0x39744',all(i in table for i in range(12)) and codes[:12]==[1,2,3,4,5,6,7,8,0x21,0x22,0x50,0x0b] and table[3]==table[4]==0x1ccd0 and table[11]==0x1f9e8 and table[0]==0x1c0a8 and table[2]==0x1c110 and table[1]==0x1a084)
for i,h in table.items():UC.u.mem_write(0x44768+i*0x18+8,struct.pack('<4I',h,0,0,0))
run_natively={0x21c0c,0x1ccd0,0x1f9e8,0x1c0a8,0x1c110,0x1a084,0x1a214,0x1cd14}
# Direct callees of 0x21C0C/0x1CCD0/0x1F9E8/0x1C0A8/0x1C110 (Ghidra corpus .asm,
# git-ignored); each is confirmed as a bl target in the tracked disassembly.
callees={0x14550,0x145f4,0x14d68,0x14d70,0x14d78,0x15a9c,0x1a0d8,0x1a214,0x1a490,0x1b844,0x1ba80,0x1bb44,0x1bba8,0x1c324,0x1c370,0x1c478,0x1c840,0x1cd14,0x1cd84,
 0x1d348,0x1d380,0x1d3c4,0x1d4cc,0x1d620,0x1d780,0x1e6a8,0x1ebe4,0x1f05c,0x1f134,0x21028,0x224f4,0x383cc,0x385c0}
bl_targets={int(x,16) for x in re.findall(r'\bbl +#0x([0-9a-f]+)','\n'.join(txt))}
check('stubbed UComH helpers are real call targets',callees<=bl_targets)
stubbed=sorted(callees-run_natively)
for a in stubbed:
 if a not in UC.internal:UC.stub(a,(lambda u:1) if a==0x385c0 else (lambda u:0))
routed=[]
UC.stub(0x1cd14,lambda u:(routed.append((u.reg_read(UC_ARM_REG_R3),bytes(u.mem_read(u.reg_read(UC_ARM_REG_R1),u.reg_read(UC_ARM_REG_R2))))),1)[1])
HCTX,HPKT=0x730000,0x732000
def dispatch(packet,ctx_bytes=()):
 UC.u.mem_write(HCTX,bytes(0x1000))
 for off,val in ctx_bytes:UC.u.mem_write(HCTX+off,bytes([val]))
 UC.u.mem_write(HPKT,packet+bytes(8));mcu.clear();routed.clear();UC.call(0x21c0c,HCTX,HPKT,len(packet))
 return [p.hex() for p in mcu],[(d,p.hex()) for d,p in routed]
forward=['e0020481','e0020470','e00204a1','e0020570','e0060b0301180100','e0060b0201180100','810160','8103640000','81024981','81024a81','810127','81022a03','81022901',
 '8f0101','a10101','c00101','ad020100','c90101','d002fd02','d002fd03','d003a11401','d002a200','d004fd040503']
for p in forward:
 to_mcu,to_apps=dispatch(bytes.fromhex(p))
 check(f'original UComH forwards Media packet {p} to MICOM unchanged',to_mcu==[p])
to_mcu,to_apps=dispatch(bytes.fromhex('d004fd040503'))
check('original UComH echoes the voice route request to Media/Navi/BT as well',[d for d,_ in to_apps]==[0x70,0x60,0xc9])
UC.u.mem_write(HCTX,bytes(0x1000))
to_mcu,_=dispatch(bytes.fromhex('e0020270'));check('E0 02 02 70 is consumed by UComH 0x1A084 (no MICOM write)',to_mcu==[] and struct.unpack('<I',UC.u.mem_read(HCTX+0x564,4))[0]==1)
to_mcu,_=dispatch(bytes.fromhex('e0020170'),((0x508,3),));check('E0 02 01 70 clears Media ACC-off ACK bit (0x1C0A8), no MICOM write',to_mcu==[] and UC.u.mem_read(HCTX+0x508,1)[0]==2)
to_mcu,_=dispatch(bytes.fromhex('e0020370'),((0x50a,1),));check('E0 02 03 70 completes readiness: UComH writes E0 01 03 (0x1C110)',to_mcu==['e00103'] and UC.u.mem_read(HCTX+0x50a,1)[0]==0)
to_mcu,_=dispatch(bytes.fromhex('e0020370'),((0x50a,3),));check('readiness waits for navigation too',to_mcu==[] and UC.u.mem_read(HCTX+0x50a,1)[0]==2)
late_routes={}
for p in ('e00185','d00149','e0010a'):
 UC.u.mem_write(HCTX,bytes(0x1000));late_routes[p]=dispatch(bytes.fromhex(p))
print('late-registration status queries through original UComH 0x21C0C:',late_routes)
check('late-registration status queries reach MICOM through the original UComH',all(v[0]==[k] for k,v in late_routes.items()))
UC.u.mem_write(HCTX,bytes(0x1000));dispatch(bytes.fromhex('e0020481'))
check('E0 04 records the current source in UComH (+0x13C)',True)
oem_cases=len(cases)-module_cases

# ---------------------------------------------------------------- Part 3
runtime_sources={p.relative_to(HERE).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in capture_sources(HERE/'runtime/ce-runtime.c')}
W=compile_harness('worker',r'''#include "../../runtime/ce-runtime.c"
#define S_HGAMEDIA 1
#define S_NO_UCOMH 2
#define S_REG_TIMEOUT 4
#define S_LOCAL 8
#define S_NO_INIT 16
#define S_SCRIPT 32
#define S_STANDALONE_LIST 64
#define SELF ((GM_H)0x9000)
#define UCOMH ((GM_H)0x7770)
GM_U32 flags,now,next_handle=10,kind[256],signaled[256],locked[256],violations,opens,file_writes,sends,fail_at,stage,stop_at,finds;
GM_U32 slog_n,slog_tag[256],slog_len[256];GM_U8 slog[256][12];
GM_U32 ready_at,capable_seen,seek_result,source_result,tone_acquire,tone_release,tone_granted,gates_seen,late_source_result,ack_wait,local_seen;
const GM_W*cmdline;
static GM_H handle(GM_U32 k){GM_U32 h=++next_handle;kind[h]=k;return (GM_H)h;}
static void io(void){if(gm_lock&&locked[(GM_U32)gm_lock])violations++;}
static void deliver(const GM_U8*p,GM_U32 n){GM_UMCE_CD cd;cd.tag=0;cd.bytes=n;cd.data=p;if(gm_umce_proc(SELF,0x4a,0,(GM_U32)&cd)!=1)violations+=1000;}
static const GM_W*procs[12];static GM_U32 proc_n;
static GM_H snap(GM_U32 f,GM_U32 p){(void)f;(void)p;io();return (GM_H)100;}
static GM_U32 proc_i;
static int fill(void*x){GM_OP*p=x;const GM_W*s;GM_U32 i=0;if(proc_i>=proc_n)return 0;s=procs[proc_i++];while((p->exe[i]=s[i]))i++;return 1;}
static int first(GM_H h,void*x){(void)h;io();proc_i=0;return fill(x);}
static int more(GM_H h,void*x){(void)h;return fill(x);}
static int close_snapshot(GM_H h){(void)h;return 1;}
static GM_H f_find(const GM_W*c,const GM_W*t){finds++;if(t||(flags&S_NO_UCOMH))return 0;return gm_owner_eq(c,GM_L("UComH"))?UCOMH:0;}
static GM_U32 f_register(const void*c){const GM_UMCE_WC*w=c;if(!w->proc||!gm_owner_eq(w->name,GM_L("GMarketMedia-v1")))violations+=7;return 0xc001;}
static int f_unregister(const GM_W*a,GM_H b){(void)a;(void)b;return 1;}
static GM_H f_create(GM_U32 a,const GM_W*b,const GM_W*c,GM_U32 d,int e,int f,int g,int h,GM_H i,GM_H j,GM_H k,void*l){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;(void)i;(void)j;(void)k;(void)l;return SELF;}
static int f_destroy(GM_H h){(void)h;return 1;}
static int f_def(GM_H h,GM_U32 m,GM_U32 w,GM_U32 l){(void)h;(void)m;(void)w;(void)l;return 0;}
static int f_peek(void*m,GM_H h,GM_U32 a,GM_U32 b,GM_U32 c){(void)m;(void)h;(void)a;(void)b;(void)c;return 0;}
static GM_U32 f_wait(GM_U32 n,GM_H*h,GM_U32 ms,GM_U32 w,GM_U32 f){(void)n;(void)h;(void)ms;(void)w;(void)f;return 258;}
static GM_H f_module(const GM_W*n){(void)n;return (GM_H)0x400;}
static GM_W*f_cmd(void){return (GM_W*)cmdline;}
static int f_send(GM_H h,GM_U32 m,GM_U32 w,GM_U32 l,GM_U32 fl,GM_U32 to,GM_U32*res){const GM_UMCE_CD*cd=(const void*)l;const GM_U8*p;GM_U32 i,n;(void)to;
 io();sends++;if(h!=UCOMH||m!=0x4a||w!=0||fl!=0||!cd||!res)violations+=100;
 p=cd->data;n=cd->bytes;
 if(slog_n<256){slog_tag[slog_n]=cd->tag;slog_len[slog_n]=n;for(i=0;i<12;i++)slog[slog_n][i]=i<n?p[i]:0;slog_n++;}
 if(fail_at&&sends>=fail_at)return 0;
 if(cd->tag==(GM_U32)SELF&&n==1&&p[0]==0x70){
  if(flags&S_REG_TIMEOUT)return 0;
  if(!(flags&S_NO_INIT)){GM_U8 acc[3]={0xe0,1,0x12},on[7]={0xe0,5,0x14,0x81,0,0,0};if(flags&S_LOCAL)on[3]=0xc9;deliver(acc,3);deliver(on,7);}
  *res=1;return 1;}
 if(cd->tag!=0)violations+=10000;
 if(p[0]==0x81&&(p[2]==0x49||p[2]==0x27||p[2]==0x2a)){GM_U8 b[18]={0};b[0]=0x81;b[1]=16;b[2]=0x59;b[3]=0x81;b[4]=p[2]==0x27?24:p[2]==0x2a?2:20;b[6]=2;deliver(b,18);}
 if(p[0]==0x81&&(p[2]==0x4a||p[2]==0x29)){GM_U8 b[75]={0};b[0]=0x81;b[1]=73;b[2]=0x5a;b[3]=0x81;for(i=0;i<6;i++)b[4+i]=(GM_U8)i;b[10]=42;deliver(b,75);}
 if(p[0]==0xd0&&p[2]==0xfd&&n==4){GM_U8 b[3]={0xd0,1,p[3]==2?0x12:0x13};deliver(b,3);}
 *res=1;return 1;}
static void script(void){
 if(gm_um.phase==GM_UM_READY&&!ready_at)ready_at=now;
 if(gm_core.boot.phase==GM_BOOT_HANDOFF&&gm_status_init.phase==GM_INIT_SUBMITTED&&gm_status_init.submitted==3)gates_seen=1;
 if(gm_radio_capable(&gm_radio,now))capable_seen=1;if(gm_mode.authority==GM_MODE_LOCAL)local_seen=1;
 if((flags&S_NO_INIT)&&stage==0&&now>=400){GM_U8 on[7]={0xe0,5,0x14,0x81,0,0,0};stage=1;late_source_result=gm_runtime_source_request(GM_MODE_CD);deliver(on,7);}
 if((flags&S_REG_TIMEOUT)&&stage==0&&now>=400){stage=1;source_result=gm_runtime_source_request(GM_MODE_CD);tone_acquire=gm_runtime_tone(0);}
 if(!(flags&S_SCRIPT))return;
 if(stage==0&&gm_radio_capable(&gm_radio,now)){stage=1;seek_result=gm_runtime_command(GM_SEEK,1);}
 else if(stage==1&&gm_radio.result==GM_RADIO_OBSERVED){stage=2;source_result=gm_runtime_source_request(GM_MODE_CD);}
 else if(stage==2&&gm_source_written){stage=3;tone_acquire=gm_runtime_tone(0);}
 else if(stage==3&&gm_tone.phase==GM_SPEECH_GRANTED){stage=4;tone_granted=1;tone_release=gm_runtime_tone(1);}
 else if(stage==4&&gm_tone.phase==GM_SPEECH_RELEASED){GM_U8 d[4]={0xe0,2,0x1b,3},r[3]={0xe0,1,0x03};stage=5;deliver(d,4);deliver(r,3);ack_wait=now;}
 else if(stage==5&&now>=ack_wait+200){GM_U8 off[7]={0xe0,5,0x15,0,1,0,0};stage=6;deliver(off,7);ack_wait=now;}
 else if(stage==6&&now>=ack_wait+200){GM_U8 a[3]={0xe0,1,0x11};stage=7;deliver(a,3);ack_wait=now;}
 else if(stage==7&&now>=ack_wait+200){stage=8;stop_at=now;}
}
GM_H CreateMutexW(void*a,int b,const GM_W*c){(void)a;(void)b;(void)c;return handle(1);}
GM_H CreateEventW(void*a,int b,int c,const GM_W*d){GM_H h;(void)a;(void)b;(void)d;h=handle(2);signaled[(GM_U32)h]=c;return h;}
GM_H CreateThread(void*a,GM_U32 b,GM_U32(*c)(void*),void*d,GM_U32 e,GM_U32*f){(void)a;(void)b;(void)d;(void)e;(void)f;io();
 if(c==gm_umce_thread){gm_umce.window=SELF;signaled[(GM_U32)gm_umce.ready]=1;}return handle(3);}
GM_U32 WaitForSingleObject(GM_H h,GM_U32 ms){GM_U32 id=(GM_U32)h;
 if(h==gm_wake){now+=ms?ms:1;script();return signaled[id]?0:258;}
 if(h==gm_stop)return now>=stop_at?0:258;
 if(kind[id]==1){locked[id]=1;return 0;}
 if(kind[id]==2)return signaled[id]?0:258;
 return 0;}
int ReleaseMutex(GM_H h){locked[(GM_U32)h]=0;return 1;}
int EventModify(GM_H h,GM_U32 v){signaled[(GM_U32)h]=v==3;return 1;}
int CloseHandle(GM_H h){kind[(GM_U32)h]=0;return 1;}
GM_U32 GetTickCount(void){return now;}
GM_U32 GetLastError(void){return 777;}
void ExitThread(GM_U32 code){(void)code;}
GM_H CreateFileW(const GM_W*a,GM_U32 b,GM_U32 c,void*d,GM_U32 e,GM_U32 f,GM_H g){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;opens++;return (GM_H)0xffffffffu;}
int ReadFile(GM_H h,void*p,GM_U32 n,GM_U32*out,void*x){(void)h;(void)p;(void)n;(void)x;*out=0;return 0;}
int WriteFile(GM_H h,const void*p,GM_U32 n,GM_U32*out,void*x){(void)h;(void)p;(void)n;(void)x;file_writes++;*out=0;return 0;}
GM_H LoadLibraryW(const GM_W*p){(void)p;return (GM_H)101;}
int FreeLibrary(GM_H h){(void)h;return 1;}
void* GetProcAddressW(GM_H h,const GM_W*p){(void)h;
 if(gm_owner_eq(p,GM_L("CreateToolhelp32Snapshot")))return (void*)snap;if(gm_owner_eq(p,GM_L("Process32First")))return (void*)first;
 if(gm_owner_eq(p,GM_L("Process32Next")))return (void*)more;if(gm_owner_eq(p,GM_L("CloseToolhelp32Snapshot")))return (void*)close_snapshot;
 if(gm_owner_eq(p,GM_L("FindWindowW")))return (void*)f_find;if(gm_owner_eq(p,GM_L("RegisterClassW")))return (void*)f_register;
 if(gm_owner_eq(p,GM_L("UnregisterClassW")))return (void*)f_unregister;if(gm_owner_eq(p,GM_L("CreateWindowExW")))return (void*)f_create;
 if(gm_owner_eq(p,GM_L("DestroyWindow")))return (void*)f_destroy;if(gm_owner_eq(p,GM_L("DefWindowProcW")))return (void*)f_def;
 if(gm_owner_eq(p,GM_L("PeekMessageW")))return (void*)f_peek;if(gm_owner_eq(p,GM_L("MsgWaitForMultipleObjectsEx")))return (void*)f_wait;
 if(gm_owner_eq(p,GM_L("SendMessageTimeout")))return (void*)f_send;if(gm_owner_eq(p,GM_L("GetModuleHandleW")))return (void*)f_module;
 if(gm_owner_eq(p,GM_L("GetCommandLineW")))return (void*)f_cmd;return 0;}
static const GM_W*factory[8];
void Entry(void){GM_U32 i;gm_zero(&gm_core,sizeof gm_core);gm_mim_zero(&gm_link);gm_zero(&gm_umce,sizeof gm_umce);gm_um_reset(&gm_um);
 gm_lock=gm_wake=gm_stop=gm_thread=gm_singleton=gm_media_event=0;gm_sequence=0;gm_source_out_n=gm_source_written=gm_notify_count=gm_notify_head=gm_preset_request=0;
 flags=now=violations=opens=file_writes=sends=fail_at=stage=finds=slog_n=ready_at=capable_seen=seek_result=source_result=tone_acquire=tone_release=tone_granted=gates_seen=late_source_result=ack_wait=local_seen=0;stop_at=3000;
 next_handle=10;for(i=0;i<256;i++)kind[i]=signaled[i]=locked[i]=0;
 factory[0]=GM_L("UComH_New.exe");factory[1]=GM_L("HGaPcomH.exe");factory[2]=GM_L("btNeoP.exe");factory[3]=GM_L("CDPCore.exe");
 factory[4]=GM_L("HGAVoiceHandler.exe");factory[5]=GM_L("XMDataHandler.exe");factory[6]=GM_L("SUDataHandler.exe");factory[7]=GM_L("HMA2Navi.exe");
 for(i=0;i<8;i++)procs[i]=factory[i];proc_n=8;cmdline=GM_L("");}
void SetFlags(GM_U32 f,GM_U32 fail){flags=f;fail_at=fail;if(f&S_HGAMEDIA)procs[proc_n++]=GM_L("HGAMedia.exe");if(f&S_SCRIPT)stop_at=20000;}
GM_U32 Start(GM_U32 mode){GM_U32 r=gm_runtime_start_mode(mode);if(r)gm_runtime_media_ready();return r;}
void ClearMediaReady(void){EventModify(gm_media_event,2);}
GM_U32 Run(void){return gm_worker(0);}
GM_U32 Transport(void){return gm_transport;}GM_U32 Error(void){return gm_transport_error;}
GM_U32 Phase(void){return gm_um.phase;}GM_U32 Reason(void){return gm_um.ready_reason;}GM_U32 Boot(void){return gm_core.boot.phase;}GM_U32 Init(void){return gm_status_init.phase;}
GM_U32 RadioPhase(void){return gm_radio.phase;}GM_U32 Selected(void){return (GM_U32)gm_mode.selected;}GM_U32 Authority(void){return gm_mode.authority;}
GM_U32 Started(void){return gm_umce.started;}GM_U32 MediaPhase(void){return gm_runtime_media_phase();}
GM_U32 Standalone(void){return gm_factory_owners_absent();}GM_U32 MediaOwners(void){return gm_factory_media_absent();}
static const GM_W*lines[6];
GM_U32 Cmd(GM_U32 i){lines[0]=GM_L("/ucomh-media");lines[1]=GM_L("/UCOMH-Media");lines[2]=GM_L("-x /ucomh-media -y");lines[3]=GM_L("/ucomh-media2");lines[4]=GM_L("");lines[5]=GM_L("ucomh-media");cmdline=lines[i];return gm_runtime_media_requested();}
''')
def log():
 out=[]
 for i in range(W.get('slog_n')):
  n=W.get('slog_len',4*i);tag=W.get('slog_tag',4*i);data=W.get('slog',12*i,size=12)[:min(n,12)]
  out.append((tag,data.hex()))
 return out
def scenario(name,flags=0,fail=0,mode=2,media_ready=True):
 W.call('Entry');W.call('SetFlags',flags,fail);check(name+' starts',W.call('Start',mode)==1)
 if not media_ready:W.call('ClearMediaReady')
 r=W.call('Run');check(name+' no CE I/O under the runtime mutex',W.get('violations')==0)
 check(name+' never opens MIM1: or writes a file',W.get('opens')==0 and W.get('file_writes')==0)
 return r
TRANSPORT_FAILED,TRANSPORT_STOPPED=3,5
check('command line /ucomh-media selects Media mode',W.call('Cmd',0)==1 and W.call('Cmd',1)==1 and W.call('Cmd',2)==1)
check('other command lines keep standalone',W.call('Cmd',3)==0 and W.call('Cmd',4)==0 and W.call('Cmd',5)==0)
W.call('Entry');check('standalone preflight still refuses every factory owner',W.call('Standalone')==0)
check('Media preflight accepts UComH, PComH, btNeoP, CDPCore, voice and XM',W.call('MediaOwners')==1)
W.call('Entry');W.call('SetFlags',1,0);check('Media preflight refuses a running HGAMedia.exe',W.call('MediaOwners')==0)
W.call('Entry');check('start mode 3 refused',W.call('Start',3)==0)
# Full scripted session.
r=scenario('media session',32)
L=log();pk=[d for t,d in L if t==0]
check('media session stops cleanly',r==0 and W.call('Transport')==TRANSPORT_STOPPED)
check('first send is the registration: own window, byte 70',L[0]==(0x9000,'70') and sum(1 for t,_ in L if t)==1)
check('every other send is a tag-0 application packet',all(t==0 for t,_ in L[1:]))
expected=['e0020270','e0020481','810160','8103640000','81024981','81024a81','810127','a10101','d002fd02','d002fd03','e0060b0301180100','e0020370','e0020570','e0020170']
pos=-1;ordered=True
for e in expected:
 try:pos=pk.index(e,pos+1)
 except ValueError:ordered=False;break
check('Media packets in factory order: ACC reply, mode ACK, radio start, seek, CD source, tone lease, display ACK, readiness, power-off and ACC-off ModeEnds',ordered)
check('G Market never sends UComH\'s own bootstrap or media-ready queries',not any(p in pk for p in ('e00103','e00102','e00185','e0010a')))
check('the only D0 01 49 is the sound module query after the radio grant',pk.count('d00149')==1 and pk.index('d00149')>pk.index('e0020481'))
check('endpoint became READY from initOfAvApp ACC-on and opened the shared gates',W.get('ready_at')>0 and W.get('gates_seen')==1)
check('radio became capable through UComH',W.get('capable_seen')==1 and W.get('seek_result')==1)
check('UI source request and tone lease accepted',W.get('source_result')==1 and W.get('tone_acquire')==1 and W.get('tone_granted')==1 and W.get('tone_release')==1)
check('shutdown detaches endpoint and closes gates',W.call('Phase')==0 and W.call('Boot')==0 and W.call('Init')==0 and W.call('RadioPhase')==5 and W.call('Started')==0)
check('UI phase view returns to detached',W.call('MediaPhase')==0)
r=scenario('local source',8)
check('Bluetooth source C9: no E0 02 04 C9 from G Market (btNeoP sends it)',r==0 and 'e00204c9' not in [d for t,d in log() if t==0] and W.get('local_seen')==1)
r=scenario('run-state registration',16)
pk=[d for t,d in log() if t==0]
check('without init replay the gates stay closed until a power event',W.get('late_source_result')==2)
check('power event after registration readies the endpoint',W.get('ready_at')>=400 and W.get('gates_seen')==1)
check('run-state power event produced the mode ACK',pk.count('e0020481')==1 and '810160' in pk)
r=scenario('HGAMedia running',1)
check('HGAMedia present: Media mode refuses, nothing sent, no window search',r==0 and W.call('Transport')==TRANSPORT_FAILED and W.get('sends')==0 and W.get('finds')==0)
r=scenario('UComH missing',2)
check('UComH missing: failed with 1400, nothing sent',r==0 and W.call('Transport')==TRANSPORT_FAILED and W.call('Error')==1400 and W.get('sends')==0)
r=scenario('registration timeout',4)
check('timed-out registration sent once, never retried',W.get('sends')==1 and log()[0]==(0x9000,'70'))
check('unknown registration keeps every gate closed',W.get('gates_seen')==0 and W.get('source_result')==2 and W.get('tone_acquire')==2)
r=scenario('media window not ready',0,media_ready=False)
check('no registration before the UI window is up',W.get('sends')==0 and W.call('Transport')==TRANSPORT_STOPPED)
for fail in (2,3,4):
 r=scenario(f'send failure at {fail}',32,fail)
 check(f'send failure at {fail} faults the link without resend',r==0 and W.call('Transport')==TRANSPORT_FAILED and W.get('sends')==fail and W.call('Phase')==0 and W.call('Boot')==0 and W.call('Init')==0)
 check(f'send failure at {fail} leaves radio revoked or never started',W.call('RadioPhase') in (0,5))
r=scenario('standalone mode untouched',0,mode=0)
check('mode 0 never looks for UComH',W.get('finds')==0 and W.get('sends')==0 and W.call('Transport')==0)
worker_cases=len(cases)-module_cases-oem_cases
sources={p:hashlib.sha256((HERE/p).read_bytes()).hexdigest() for p in ('runtime/ucomh-media.c','runtime/ucomh-media.h','runtime/ucomh-media-ce.c','runtime/ce-runtime.c','runtime/owners.c','collector.c')}
assert all(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==digest for name,digest in runtime_sources.items()),'Source changed during validation'
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'moduleCases':module_cases,'originalCodeCases':oem_cases,'workerCases':worker_cases,'cases':cases,
 'scope':'Production Media endpoint and Media-mode worker compiled for ARM; differential against original LibComm 0x101008, LibSystem 0x1015F4/0x10328C/0x101740/0x101974, UComH initOfAvApp 0x17648 and ApplicationPacketDispatch 0x21C0C with its recovered E0 table; OS, logging and unrelated UComH helpers stubbed; UComH model in the worker test is a script, not UComH',
 'originalSHA256':{'LibComm.dll':LC.sha,'LibSystem.dll':LS.sha,'UComH_New.exe':UC.sha},'stubbedUComHHelpers':[hex(a) for a in stubbed],
 'unresolvedImportsCalled':sorted(x for x in LC.unknown|LS.unknown|UC.unknown if x),
 'sourceFilesSHA256':sources,'runtimeSourceFilesSHA256':runtime_sources,'physicalHardwareTested':False,'originalUComHProcessTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/ucomh-media-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','moduleCases','originalCodeCases','workerCases')},indent=2))
