"""Execute production ARM sound foundation and compare original LibSound vectors."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];BUILD=HERE/'build/sound-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
code='''#include "../../runtime/sound.c"
GM_SOUND sound;GM_BOOT boot;GM_STATUS_INIT init;GM_U8 packet[8];GM_U32 length,ticket,now;
void Reset(void){GM_U32 i;gm_sound_reset(&sound);for(i=0;i<sizeof boot;i++)((GM_U8*)&boot)[i]=0;for(i=0;i<sizeof init;i++)((GM_U8*)&init)[i]=0;
 boot.phase=GM_BOOT_HANDOFF;boot.epoch=1;boot.seen_ready=boot.seen_acc=1;init.phase=GM_INIT_SUBMITTED;init.epoch=1;init.submitted=3;now=100;}
void Entry(void){Reset();}
GM_U32 Begin(GM_U32 transport,int owner){return gm_sound_begin(&sound,&boot,&init,transport,owner,now);}
GM_U32 Next(void){return gm_sound_next(&sound,now,packet,&length,&ticket);}
GM_U32 Request(GM_U32 op,int arg){return gm_sound_request(&sound,op,arg,now,packet,&length,&ticket);}
GM_U32 Written(GM_U32 result,GM_U32 actual){return gm_sound_written(&sound,sound.epoch,ticket,result,actual,5,now);}
GM_U32 StaleWritten(GM_U32 epoch,GM_U32 id){return gm_sound_written(&sound,epoch,id,GM_SUBMITTED,5,0,now);}
GM_U32 Receive(const GM_U8*p,GM_U32 n){return gm_sound_receive(&sound,p,n,now);}
GM_U32 Capable(void){return gm_sound_capable(&sound,now);}
void Tick(GM_U32 value){now=value;gm_sound_tick(&sound,now);}
void Revoke(void){gm_sound_revoke(&sound,1167);}
'''
(BUILD/'harness.c').write_text(code);(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x11000; .text : { *(.text*) *(.rodata*) } . = ALIGN(4096); .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) } }\n')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
subprocess.run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-fno-stack-protector','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],check=True)
subprocess.run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-femit-bin='+str(BUILD/'harness.elf'),'-fentry=Entry'],check=True)
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x400000);cpu.mem_map(0x700000,0x100000)
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
 for section in elf.iter_sections():
  if section['sh_flags']&2 and section['sh_type']!='SHT_NOBITS':cpu.mem_write(section['sh_addr'],section.data())
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3];cases=[]
def call(name,*args):
 for reg,value in zip(REGS,list(args)+[0]*4):cpu.reg_write(reg,value&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x7ff000);cpu.reg_write(UC_ARM_REG_LR,0x700000);cpu.emu_start(symbols[name],0x700000,count=200000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x700000;return cpu.reg_read(UC_ARM_REG_R0)
def get(name,index=0):return struct.unpack('<I',cpu.mem_read(symbols[name]+index*4,4))[0]
def put(name,index,value):cpu.mem_write(symbols[name]+index*4,struct.pack('<I',value&0xffffffff))
def check(name,ok):assert ok,name;cases.append(name)
def packet():return bytes(cpu.mem_read(symbols['packet'],get('length')))
def receive(data):cpu.mem_write(0x710000,data);return call('Receive',0x710000,len(data))
def basic(volume=17,mute=1):return bytes((0xd0,13,0x59,volume,mute))+bytes(10)
def prime(volume=17,mute=1):
 call('Reset');assert call('Begin',1,1)==1 and call('Next')==0 and packet()==bytes.fromhex('d00149') and call('Written',5,3)==5 and receive(basic(volume,mute))==0 and call('Capable')==1
def submit():return call('Written',5,get('length'))
original_script=ROOT/'analysis/radio-re/verify-original-sound.py';subprocess.run([sys.executable,str(original_script)],check=True,stdout=subprocess.DEVNULL)
original_path=ROOT/'analysis/radio-re/original-sound-arm-validation.json';original=json.loads(original_path.read_text());assert original['passed']
vectors={v['value']:bytes.fromhex(v['packet']) for v in original['vectors'] if v['operation']=='volume'}
for value in range(64):
 prime();check('volume vector original '+str(value),call('Request',1,value)==0 and packet()==vectors[value]);check('volume submitted '+str(value),submit()==5)
 check('volume readback '+str(value),receive(bytes((0xd0,2,0xb1,value)))==0 and get('sound',23)==10 and not get('sound',18))
for muted,wire in [(0,1),(1,0)]:
 prime();check('mute wire '+str(muted),call('Request',2,muted)==0 and packet()==bytes((0xd0,2,0xa2,wire)));submit()
 check('mute observed '+str(muted),receive(bytes((0xd0,2,0xb2,wire)))==0 and get('sound',23)==10)
for previous in [0,1,2,0x99]:
 for value in range(256):
  prime(17,previous);receive(bytes((0xd0,2,0xb1,value)));check('scalar semantics %d prior %d'%(value,previous),get('sound',5)==value&63 and get('sound',8)==(0x99 if previous==0x99 else 1))
for size in range(3,15):
 prime();before=bytes(cpu.mem_read(symbols['sound'],100));data=bytes((0xd0,size-2,0x59))+bytes(size-3)
 check('truncated full record '+str(size),receive(data)==3 and bytes(cpu.mem_read(symbols['sound'],100))==before)
for data in [bytes.fromhex('d002b203'),basic(64,1),basic(17,3),bytes.fromhex('d003b201'),bytes.fromhex('d00059')]:
 prime();before=bytes(cpu.mem_read(symbols['sound'],100));check('malformed '+data.hex(),receive(data)==3 and bytes(cpu.mem_read(symbols['sound'],100))==before)
for op,arg in [(0,0),(3,0),(1,-1),(1,64),(2,-1),(2,2)]:
 prime();check('invalid request '+str((op,arg)),call('Request',op,arg)==3 and get('length')==0)
prime();call('Request',1,17);submit();check('busy after write',call('Request',2,1)==4)
check('unrelated mute reply not volume outcome',receive(bytes.fromhex('d002b200'))==0 and get('sound',18)==2)
check('matching new volume observation',receive(bytes.fromhex('d002b111'))==0 and get('sound',23)==10)
prime();call('Request',1,20);submit();check('different volume remains pending',receive(bytes.fromhex('d002b112'))==0 and get('sound',18)==2)
call('Tick',2100);check('timeout unknown no replay',get('sound',23)==7 and get('sound',0)==3 and call('Capable')==0)
check('timeout permits only status query',call('Next')==0 and packet()==bytes.fromhex('d00149'));submit();receive(basic(18,1));check('fresh state recovers without claiming command success',call('Capable')==1 and get('sound',23)==7)
for result,count in [(7,5),(5,4)]:
 prime();call('Request',1,20);check('failed/short write unknown '+str((result,count)),call('Written',result,count)==7 and not call('Capable') and call('Next')==2)
prime();call('Request',1,20);epoch=get('sound',1);ticket=get('ticket');check('stale completion rejected',call('StaleWritten',epoch+1,ticket)==8)
prime();call('Tick',3100);check('freshness inclusive',call('Capable')==1);call('Tick',3101);check('expiry drops capability',call('Capable')==0)
call('Tick',8101);check('missing reacquisition revokes',get('sound',0)==4)
prime();call('Request',1,20);submit();call('Revoke');check('revoke clears pending unknown',get('sound',23)==7 and not call('Capable') and receive(basic())==2)
for owner,transport in [(0,1),(2,1),(1,0)]:call('Reset');check('invalid owner/transport '+str((owner,transport)),call('Begin',transport,owner)==3)
call('Reset');put('boot',0,0);check('bootstrap required',call('Begin',1,1)==2)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[Path(__file__),HERE/'runtime/sound.c',HERE/'runtime/sound.h',HERE/'runtime/protocol.h',HERE/'runtime/bootstrap.h',HERE/'runtime/status-init.h']
report=dict(passed=True,compiledARM=True,caseCount=len(cases),cases=cases,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in files},originalProofSHA256=sha(original_path),originalCaseCount=original['caseCount'],fixtureELFSHA256=sha(BUILD/'harness.elf'),standaloneFoundationOnly=True,nativeWorkerTested=False,physicalAudioTested=False,
 scope='Actual production sound module executed as ARM. Boot/status/grant inputs are explicit fixtures; original LibSound serializer/parser comparisons are separate. No native worker integration or physical amp readiness follows.')
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE.parent/'GMarket-replacement-v1-candidate/sound-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['cases','sourceSHA256']},indent=2))
