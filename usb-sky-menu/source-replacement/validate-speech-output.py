"""Execute the maintained SpeechPAK output table and PCM owner as ARM code."""
from pathlib import Path
import hashlib, json, struct, subprocess, sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
names=('runtime/speech-output.c','runtime/speech-output.h','runtime/pcm-ce.c','runtime/pcm-out.c','runtime/pcm-out.h','runtime/speech-use.h','runtime/protocol.h','validate-speech-output.py')
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
hashes={name:digest(HERE/name) for name in names}
BUILD=HERE/'build/speech-output-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/pcm-ce.c"
#include "../../runtime/speech-output.c"
GM_SPEECH_OUTPUT output;GM_SPEECH_USE grant;GM_U8 samples[16384];
GM_U32 counts[6],fail,synchronous,now,waits,complete_at,revoke_at,change_at,break_at,frozen,missing;
GM_U32 format[5],abi;
GM_U32 waveOutOpen(GM_U32*h,GM_U32 d,const GM_PCM_FORMAT*f,GM_U32 cb,GM_U32 ctx,GM_U32 flags){
 GM_U32 i;counts[0]++;if(d!=1||cb!=(GM_U32)gm_pcm_callback||ctx!=(GM_U32)&output.playback||flags!=0x30000)abi=1;
 for(i=0;i<18;i++)((GM_U8*)format)[i]=((const GM_U8*)f)[i];if(!missing)*h=77;return fail==1?31:0;
}
GM_U32 waveOutPrepareHeader(GM_U32 w,GM_PCM_HEADER*h,GM_U32 n){counts[1]++;if(w!=77||n!=32)abi=2;h->flags|=2;return fail==2?31:0;}
GM_U32 waveOutWrite(GM_U32 w,GM_PCM_HEADER*h,GM_U32 n){counts[2]++;if(w!=77||n!=32)abi=3;
 if(synchronous){h->flags|=1;gm_pcm_callback(w,0x3bd,&output.playback,(GM_U32)h,0);}return fail==3?31:0;}
GM_U32 waveOutUnprepareHeader(GM_U32 w,GM_PCM_HEADER*h,GM_U32 n){counts[3]++;if(w!=77||n!=32)abi=4;return fail==4?31:0;}
GM_U32 waveOutReset(GM_U32 w){counts[4]++;if(w!=77)abi=5;return fail==5?31:0;}
GM_U32 waveOutClose(GM_U32 w){counts[5]++;if(w!=77)abi=6;return fail==6?31:0;}
GM_U32 Clock(void){return now;}
void Wait(GM_U32 ms){GM_U32 i;waits++;if(!frozen)now+=ms;
 if(complete_at&&waits==complete_at)for(i=0;i<8;i++){GM_PCM_BUFFER*b=&output.playback.buffers[i];if(b->phase==GM_PCM_QUEUED){b->header.flags|=1;gm_pcm_callback(77,0x3bd,&output.playback,(GM_U32)&b->header,0);}}
 if(revoke_at&&waits==revoke_at)gm_speech_output_revoke(&output);
 if(change_at&&waits==change_at)grant.epoch++;
 if(break_at&&waits==break_at)gm_output_break(&output);
}
void Entry(void){GM_U32 i;gm_speech_output_init(&output);gm_pcm_zero(&grant,sizeof grant);
 grant.phase=GM_SPEECH_GRANTED;grant.epoch=1;fail=synchronous=now=waits=complete_at=revoke_at=change_at=break_at=frozen=missing=abi=0;
 for(i=0;i<6;i++)counts[i]=0;
}
GM_U32 Bind(void){return gm_speech_output_bind(&output,&gm_pcm_ce_api,&grant,Clock,Wait);}
GM_U32 BadBind(GM_U32 n){GM_PCM_API api=gm_pcm_ce_api;if(n==0)return gm_speech_output_bind(&output,&api,&grant,0,Wait);
 if(n==1)return gm_speech_output_bind(&output,&api,&grant,Clock,0);api.write=0;return gm_speech_output_bind(&output,&api,&grant,Clock,Wait);}
GM_U32 Op(GM_U32 i){return ((GM_U32(*)(void*))output.table[i])((void*)output.table[1]);}
GM_U32 Put(GM_U32 n){return ((GM_U32(*)(void*,const void*,GM_U32))output.table[5])((void*)output.table[1],samples,n);}
GM_U32 NullPut(GM_U32 n){return ((GM_U32(*)(void*,const void*,GM_U32))output.table[5])((void*)output.table[1],0,n);}
GM_U32 Table(void){return (GM_U32)output.table;}GM_U32 Context(void){return (GM_U32)&output;}
GM_U32 Copied(GM_U32 i){return (GM_U32)output.playback.buffers[i].bytes;}
GM_U32 Length(GM_U32 i){return output.playback.buffers[i].header.length;}
GM_U32 Phase(void){return output.playback.phase;}GM_U32 Wave(void){return output.playback.wave;}
GM_U32 Failed(void){return output.failed;}GM_U32 Error(void){return output.error;}GM_U32 Cause(void){return output.cause_error;}
void SetTime(GM_U32 v){now=v;}
void Grant(GM_U32 phase,GM_U32 epoch,GM_U32 detached){grant.phase=phase;grant.epoch=epoch;grant.detached=detached;}
void Fault(GM_U32 v){fail=v;}void Complete(GM_U32 v){complete_at=v;}void RevokeAt(GM_U32 v){revoke_at=v;}
void ChangeAt(GM_U32 v){change_at=v;}void Freeze(void){frozen=1;}void Sync(void){synchronous=1;}void Missing(void){missing=1;}
void BreakAt(GM_U32 v){break_at=v;}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for command in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],
 [str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]):
 result=subprocess.run(command,capture_output=True,text=True)
 if result.returncode:raise RuntimeError(result.stdout+result.stderr)
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for addr,data in sections:cpu.mem_write(addr,data)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ff00);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(symbols[name],0x8fff0,count=60000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,'Incomplete production callback: '+name
 return cpu.reg_read(UC_ARM_REG_R0)
def values(name,n=1):return struct.unpack('<'+'I'*n,bytes(cpu.mem_read(symbols[name],n*4)))
def counts():return values('counts',6)
cases=[]
def check(name,ok):
 assert ok,(name,counts(),values('now'),values('waits'));cases.append(name)
def begin():call('Entry');assert call('Bind')==0;assert call('Op',4)==0
raw=bytes((i*37+1)%256 for i in range(16384))
call('Entry');check('bind output table',call('Bind')==0)
table=struct.unpack('<9I',bytes(cpu.mem_read(call('Table'),36)))
check('36-byte ARM table and stable context',table[0]==36 and table[1]==call('Context') and all(table[2:]))
before=counts();check('rebind refused without mutation',call('Bind')==4 and counts()==before)
for index in (2,3,8):check('factory noop slot '+str(index),call('Op',index)==0 and counts()==before)
check('factory output open slot',call('Op',4)==0 and values('abi')==(0,))
check('factory mono 22000 format',bytes(cpu.mem_read(symbols['format'],18))==struct.pack('<HHIIHHH',1,1,22000,44000,2,16,0))
for n in (1,4,400,512,4160,8192):
 begin();cpu.mem_write(symbols['samples'],raw)
 check('sample-count conversion '+str(n),call('Put',n)==0 and call('Length',0)==n*2)
 check('complete stable PCM copy '+str(n),bytes(cpu.mem_read(call('Copied',0),n*2))==raw[:n*2])
 cpu.mem_write(symbols['samples'],bytes(16384));check('caller edits do not change copied PCM '+str(n),bytes(cpu.mem_read(call('Copied',0),n*2))==raw[:n*2])
 before=counts();check('break retains wave and avoids driver calls '+str(n),call('Op',6)==0 and call('Wave')==77 and counts()==before)
 check('cancelled write is discarded without failure '+str(n),call('Put',n)==0 and counts()==before and call('Cause')==0)
 check('owner cancellation cleanup '+str(n),call('Op',7)==0 and call('Wave')==0)
for n in (8193,0x80000000,0xffffffff):
 begin();before=counts();check('overflow and oversize refusal '+str(n),call('Put',n)==1 and counts()==before and call('Cause')==87)
 check('invalid input retained as failure after cleanup '+str(n),call('Op',7)==1 and call('Wave')==0)
begin();before=counts();check('empty callback no submission',call('NullPut',0)==0 and counts()==before)
check('nonempty null data refused',call('NullPut',1)==1 and counts()==before)
for arg in (0,1,2):
 call('Entry');check('missing binding dependency '+str(arg),call('BadBind',arg) in (2,3) and counts()==(0,0,0,0,0,0))
for phase,epoch,detached in ((0,1,0),(3,1,0),(2,0,0),(2,1,1)):
 call('Entry');call('Bind');call('Grant',phase,epoch,detached)
 check('no open without authority '+str((phase,epoch,detached)),call('Op',4)==1 and counts()==(0,0,0,0,0,0))
begin()
for _ in range(8):assert call('Put',4160)==0
before=counts();call('BreakAt',2)
check('Stop interrupts a full queue without concurrent wave calls',call('Put',4160)==0 and values('waits')==(2,) and counts()==before and call('Wave')==77 and call('Cause')==0)
check('owner closes interrupted full queue after write return',call('Op',7)==0 and call('Wave')==0 and counts()[4:]==(1,1))
begin();call('Fault',3);assert call('Put',4160)==1
before=counts();check('Break cannot erase preceding driver failure',call('Op',6)==0 and counts()==before and call('Put',4160)==1 and call('Cause')==31)
call('Fault',0);check('cancelled close preserves preceding driver failure',call('Op',7)==1 and call('Wave')==0 and call('Cause')==31)
for start in (0,0xfffffff0):
 begin();call('SetTime',start)
 for _ in range(8):assert call('Put',4160)==0
 before=counts();call('Complete',3)
 check('full queue waits for completion before one submission '+str(start),call('Put',4160)==0 and values('waits')==(3,) and counts()[2]==before[2]+1)
 call('Op',6)
 for mode in ('clock','frozen','revoked','epoch'):
  begin();call('SetTime',start)
  for _ in range(8):assert call('Put',4160)==0
  if mode=='frozen':call('Freeze')
  elif mode=='revoked':call('RevokeAt',2)
  elif mode=='epoch':call('ChangeAt',2)
  before=counts();check('bounded queue failure '+str((start,mode)),call('Put',4160)==1 and counts()[2]==before[2] and values('waits')[0]<=500)
  check('no replay after queue failure '+str((start,mode)),call('Put',4160)==1 and counts()[2]==before[2])
  check('explicit close preserves queue failure '+str((start,mode)),call('Op',7)==1 and call('Wave')==0)
for start in (0,0xfffffff0):
 begin();call('SetTime',start);call('Put',4160);call('Complete',3)
 check('normal close drains before reset '+str(start),call('Op',7)==0 and counts()[3:]==(1,1,1) and values('waits')==(3,))
 begin();call('SetTime',start);call('Put',4160)
 check('drain stall is failure despite successful cleanup '+str(start),call('Op',7)==1 and call('Cause')==1460 and call('Wave')==0)
begin();call('Put',4160);call('Freeze');before=counts()
check('frozen clock bounded drain',call('Op',7)==1 and values('waits')==(3000,) and counts()[4:]==(1,1))
begin();call('Put',4160);call('RevokeAt',2)
check('revocation interrupts drain and cleans',call('Op',7)==1 and values('waits')==(2,) and call('Wave')==0)
for fault in range(1,7):
 call('Entry');call('Bind')
 if fault==1:call('Fault',fault);result=call('Op',4)
 else:
  assert call('Op',4)==0
  if fault in (2,3):call('Fault',fault);result=call('Put',4160)
  else:call('Put',4160);call('Complete',1);call('Fault',fault);result=call('Op',7)
 check('wave error preserves owner '+str(fault),result==1 and call('Wave')==77 and call('Cause')==31)
 before=counts();check('failed output cannot replay '+str(fault),call('Put',4160)==1 and counts()[2]==before[2])
 call('Fault',0);check('explicit error cleanup retains cause '+str(fault),call('Op',7)==1 and call('Wave')==0 and call('Cause')==31)
 check('explicit new session after known cleanup '+str(fault),call('Op',4)==0 and call('Cause')==0);call('Op',7)
call('Entry');call('Bind');call('Missing');check('missing driver handle stays unknown',call('Op',4)==1 and call('Op',7)==1 and call('Phase')==3)
begin();call('Sync');check('synchronous completion followed by drain',call('Put',4160)==0 and call('Op',7)==0 and counts()==(1,1,1,1,1,1))
# Original SDK uses the supplied output context, unlike microphone constructor.
import pefile
sdk_path=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll'
sdk=pefile.PE(str(sdk_path));image=sdk.get_memory_mapped_image();base=sdk.OPTIONAL_HEADER.ImageBase
cpu.mem_map(base,(len(image)+4095)&~4095);cpu.mem_write(base,image)
def init_fixture(u,pc,size,unused):
 u.reg_write(UC_ARM_REG_R0,0);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
for pc in (0x100091a0,0x10009208):cpu.hook_add(UC_HOOK_CODE,init_fixture,begin=pc,end=pc)
symbols.update(SdkConstruct=0x1002799c,SdkOpen=0x10027af0,SdkWrite=0x10027b74,SdkClose=0x10027a90)
OBJECT=0x710000;WRITTEN=0x710100
for byte_count in (2,22,4096,8320):
 call('Entry');call('Bind');call('Sync');cpu.mem_write(symbols['samples'],raw)
 table=struct.unpack('<9I',cpu.mem_read(call('Table'),36));cpu.mem_write(OBJECT,bytes(64))
 cpu.mem_write(0x71ff00,struct.pack('<6I',table[4],table[6],table[7],table[5],table[8],table[1]))
 check('SDK constructor retains supplied output context '+str(byte_count),call('SdkConstruct',OBJECT,22000,table[2],table[3])==0 and struct.unpack('<I',cpu.mem_read(OBJECT+0x28,4))[0]==table[1] and not any(counts()))
 check('SDK start opens actual maintained output '+str(byte_count),call('SdkOpen',OBJECT)==0 and values('abi')==(0,))
 cpu.mem_write(WRITTEN,struct.pack('<I',0xdeadbeef))
 check('SDK byte write succeeds through sample callback '+str(byte_count),call('SdkWrite',OBJECT,symbols['samples'],byte_count,WRITTEN)==0 and struct.unpack('<I',cpu.mem_read(WRITTEN,4))[0]==byte_count)
 check('SDK write chunks bounded PCM bytes '+str(byte_count),counts()[2]==(byte_count+4095)//4096 and call('Length',0)==(byte_count%4096 or 4096))
 last=byte_count%4096 or 4096;check('SDK write preserves final source bytes '+str(byte_count),bytes(cpu.mem_read(call('Copied',0),last))==raw[byte_count-last:byte_count])
 check('SDK stop drains and closes maintained output '+str(byte_count),call('SdkClose',OBJECT)==0 and call('Wave')==0 and call('Phase')==0)
call('Entry');call('Bind');call('Fault',1);table=struct.unpack('<9I',cpu.mem_read(call('Table'),36));cpu.mem_write(OBJECT,bytes(64));cpu.mem_write(0x71ff00,struct.pack('<6I',table[4],table[6],table[7],table[5],table[8],table[1]))
check('SDK constructor does not open wave',call('SdkConstruct',OBJECT,22000,table[2],table[3])==0 and not any(counts()))
check('SDK maps failed output open to shared error',call('SdkOpen',OBJECT)==0x87602001 and call('Cause')==31 and call('Wave')==77)
assert all(digest(HERE/name)==value for name,value in hashes.items())
contract_path=ROOT/'analysis/bluetooth-re/speech-output-contract-validation.json'
contract=json.loads(contract_path.read_text());assert contract['passed']
assert contract['validatorSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_output_contract.py')
for name,identity in contract['originals'].items():
 assert identity['sha256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'/name)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'originalSdkSHA256':digest(sdk_path),'originalSdkOutputChained':True,
 'scope':'Production SpeechPAK output callback table, exact PCM copies, bounded queue/drain waits, wrap/frozen clocks, revocation/cancellation and all wave faults; original SDK ARM output constructor/start/write/stop chained to production callbacks with fixture object initialization and wave APIs; no whole SDK engine execution',
 'sourceFilesSHA256':hashes,'originalContractSHA256':digest(contract_path),
 'originalAudioOutSHA256':digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/audioout.dll'),
 'physicalHardwareTested':False,'controllerIntegrated':False,'speechEngineInitialized':False}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-output-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:report[key] for key in ('passed','compiledARM','caseCount','scope')},indent=2))
