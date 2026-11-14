"""Execute the production ARM navigation bridge with faulted CE API fixtures."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/nav-owner-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('''#include "../../runtime/legacy.c"
#include "../../runtime/nav-owner.c"
GM_NAV_OWNER owner;GM_LEGACY_INPUT input;GM_U8 data[257];GM_U32 nav_pid=600,media_pid=700,alive=1,send_ok=1,error=1234,sends,timeout,flags,nav_wait=258,media_wait=258,drfish_wait=258,process_ok=1;
GM_U32 GetWindowThreadProcessId(GM_NH h,GM_U32*p){if(!alive)return 0;if(h==(GM_NH)60)*p=nav_pid;else if(h==(GM_NH)70)*p=media_pid;else if(h==(GM_NH)40)*p=400;else return 0;return 99;}
GM_U32 SendMessageTimeout(GM_NH h,GM_U32 m,GM_U32 w,GM_U32 l,GM_U32 f,GM_U32 t,GM_U32*r){(void)h;(void)m;(void)w;(void)l;sends++;flags=f;timeout=t;*r=1;return send_ok;}
GM_U32 GetLastError(void){return error;}
GM_U32 GetProcessId(GM_NH h){if(!process_ok)return 0;return h==(GM_NH)100?600:h==(GM_NH)200?700:h==(GM_NH)300?400:0;}
GM_U32 WaitForSingleObject(GM_NH h,GM_U32 t){(void)t;return h==(GM_NH)100?nav_wait:h==(GM_NH)200?media_wait:h==(GM_NH)300?drfish_wait:0xffffffffu;}
void Entry(void){gm_nav_reset(&owner);sends=0;nav_pid=600;media_pid=700;alive=send_ok=process_ok=1;nav_wait=media_wait=drfish_wait=258;}
GM_U32 Expect(GM_U32 id,GM_U32 pid){return gm_nav_expect(&owner,id,pid,id==0x60?100:id==0x70?200:300);}
GM_U32 Bind(GM_U32 id,GM_U32 pid,GM_U32 process){return gm_nav_expect(&owner,id,pid,process);}
GM_U32 Admit(GM_U32 tag,GM_U32 n){return gm_nav_admit(&owner,tag,n,data);}
GM_U32 MCU(GM_U32 n){return gm_nav_mcu(&owner,data,n);}
int Pop(void){return gm_nav_pop(&owner,&input);}
GM_U32 Process(void){return gm_nav_process(&owner,&input);}
GM_U32 Send(void){return gm_nav_send(&owner);}
GM_U32 Count(void){return owner.count;}
GM_U32 Nav(void){return owner.registry.navigation;}
GM_U32 DrFish(void){return owner.registry.drfish;}
GM_U32 Deliveries(void){return owner.delivered;}
GM_U32 Unknown(void){return owner.unknown;}
GM_U32 Error(void){return owner.last_error;}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 r=subprocess.run(args,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')])
run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,data in sections:cpu.mem_write(a,data)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ef00);cpu.reg_write(UC_ARM_REG_LR,0x71fff0)
 cpu.emu_start(symbols[name],0x71fff0,count=500000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x71fff0,name+' did not return'
 return cpu.reg_read(UC_ARM_REG_R0)
def setvalue(name,value):cpu.mem_write(symbols[name],struct.pack('<I',value))
def value(name):return struct.unpack('<I',cpu.mem_read(symbols[name],4))[0]
def admit(p,tag):cpu.mem_write(symbols['data'],p);return call('Admit',tag,len(p))
def register(id,window,pid):
 assert call('Expect',id,pid)==0
 assert admit(bytes([id]),window)==1 and call('Pop')==1
 return call('Process')
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
call('Entry');check('unexpected process rejected on worker',admit(b'\x60',60)==1 and call('Pop')==1 and call('Process')==8 and call('Nav')==0)
check('zero PID invalid',call('Expect',0x60,0)==3)
check('unknown process role invalid',call('Expect',0x99,999)==3)
check('fixed expected PID',call('Expect',0x60,600)==0 and call('Expect',0x60,601)==8)
check('unauthenticated app packet unavailable',admit(b'\xe0\x01\x12',0)==2 and call('Count')==0)
for p,tag in ((b'',60),(b'\x61',60),(b'\x60',0),(b'\xe0\x00\x12',0),(b'\xe0\x01\x12\x00',0)):
 check('malformed input '+p.hex(),admit(p,tag)==3 and call('Count')==0)
for i in range(16):check('bounded admission '+str(i),admit(b'\x60',60)==1)
check('queue full preserves contents',admit(b'\x60',60)==4 and call('Count')==16)
cpu.mem_write(symbols['data'],b'\x40')
check('queued copy independent of input buffer',call('Pop')==1 and call('Process')==1 and call('Nav')==60)
call('Entry');call('Expect',0x60,600);setvalue('nav_pid',601);check('wrong live window PID rejected',admit(b'\x60',60)==1 and call('Pop')==1 and call('Process')==8 and call('Nav')==0)
call('Entry');check('trusted media registration',register(0x70,70,700)==1)
check('trusted NAV registration',register(0x60,60,600)==1)
for i in range(3):check('bounded worker introduction send '+str(i),call('Send')==5)
check('exact introduction queue drained',call('Send')==2 and call('Deliveries')==3 and value('sends')==3)
check('CE-compatible bounded timeout',value('flags')==0 and value('timeout')==1000)
check('registered role cannot change process',call('Expect',0x60,601)==8)
call('Entry');register(0x70,70,700);register(0x60,60,600);setvalue('media_pid',701)
check('destination PID rechecked before send',call('Send')==7 and call('Unknown')==1 and value('sends')==0 and call('Error')==6)
setvalue('alive',0)
check('dead destination records immediate CE error',call('Send')==7 and call('Error')==1234 and value('sends')==0)
setvalue('alive',1);setvalue('send_ok',0)
check('timeout remains unknown',call('Send')==7 and call('Unknown')==3 and call('Deliveries')==0 and call('Error')==1234)
check('failed sends never retried automatically',call('Send')==2 and value('sends')==1)
call('Entry');check('reset clears peer authority',call('Nav')==0 and call('Send')==2 and call('Unknown')==0)
call('Entry');check('handle identity must match expected PID',call('Bind',0x60,601,100)==8 and call('Nav')==0)
check('zero process handle invalid',call('Bind',0x60,600,0)==3)
setvalue('nav_wait',0);check('exited process cannot bind',call('Expect',0x60,600)==8)
setvalue('nav_wait',0xffffffff);check('wait failure preserves CE error',call('Expect',0x60,600)==8 and call('Error')==1234)
call('Entry');setvalue('process_ok',0);check('process identity API failure preserved',call('Expect',0x60,600)==8 and call('Error')==1234)
call('Entry');call('Expect',0x60,600);admit(b'\x60',60);call('Pop');setvalue('nav_wait',0)
check('peer exit before registration rejected',call('Process')==8 and call('Nav')==0)
call('Entry');register(0x70,70,700);register(0x60,60,600);setvalue('media_wait',0)
check('same PID window cannot revive exited process',call('Send')==7 and call('Unknown')==1 and value('sends')==0)
check('process cannot be rebound to a different handle',call('Bind',0x60,600,200)==8)
call('Entry');check('retained DrFish role authenticated',register(0x40,40,400)==1 and call('DrFish')==40)
check('DrFish registration invents no startup message',call('Send')==2 and value('sends')==0)
call('Entry');register(0x60,60,600);call('Send');cpu.mem_write(symbols['data'],bytes.fromhex('e002de73'))
check('application IPC cannot forge routed MCU event',call('Admit',0,4)==2 and call('Count')==0 and call('Send')==2)
check('private worker queues navigation event',call('MCU',4)==1 and value('sends')==1)
check('queued event delivered through bounded sender',call('Send')==5 and value('sends')==2)
check('event delivery does not automatically repeat',call('Send')==2 and value('sends')==2)
call('MCU',4);setvalue('nav_wait',0)
check('peer exit between route and send remains unknown',call('Send')==7 and value('sends')==2 and call('Unknown')==1)
call('Entry');cpu.mem_write(symbols['data'],bytes.fromhex('e001de'))
check('no retained endpoint no route',call('MCU',3)==2 and call('Send')==2)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'scope':'Production bounded navigation bridge with simulated CE identity and timeout APIs; no physical hardware or full navigation acceptance',
 'navOwnerSHA256':hashlib.sha256((HERE/'runtime/nav-owner.c').read_bytes()).hexdigest(),'navOwnerHeaderSHA256':hashlib.sha256((HERE/'runtime/nav-owner.h').read_bytes()).hexdigest(),
 'legacySHA256':hashlib.sha256((HERE/'runtime/legacy.c').read_bytes()).hexdigest(),
 'navRouteSHA256':hashlib.sha256((HERE/'runtime/nav-route.c').read_bytes()).hexdigest(),'navRouteHeaderSHA256':hashlib.sha256((HERE/'runtime/nav-route.h').read_bytes()).hexdigest(),'physicalHardwareTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/nav-owner-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
