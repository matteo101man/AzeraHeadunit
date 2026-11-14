"""Execute production ARM capture ownership code with faulting wave fixtures.
No live microphone, SDK initialization, recognition, or driver timing proof.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/pcm-in-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/pcm-in-ce.c"
#include "../../runtime/speech-input.c"
GM_PCM_IN state;GM_U32 counts[7],fail,nth,err,sync,nohandle,format[5],device,abi;
GM_SPEECH_INPUT input;GM_SPEECH_ENGINE bridge_engine;GM_U32 clock_now;
const void*out;GM_U32 samples;
GM_U32 fault(GM_U32 op){counts[op]++;return fail==op+1&&(!nth||nth==counts[op])?err:0;}
GM_U32 waveInOpen(GM_U32*h,GM_U32 d,const GM_PCM_FORMAT*f,GM_U32 cb,GM_U32 ctx,GM_U32 flags){GM_U32 i;device=d;for(i=0;i<18;i++)((GM_U8*)format)[i]=((const GM_U8*)f)[i];if(cb!=(GM_U32)gm_input_callback||(ctx!=(GM_U32)&state&&ctx!=(GM_U32)&input.capture)||flags!=0x30000)abi=1;if(!nohandle)*h=77;return fault(0);}
GM_U32 waveInPrepareHeader(GM_U32 w,GM_PCM_HEADER*p,GM_U32 n){if(w!=77||n!=32||p->length!=2200)abi=2;p->flags|=2;return fault(1);}
GM_U32 waveInAddBuffer(GM_U32 w,GM_PCM_HEADER*p,GM_U32 n){if(w!=77||n!=32||!(p->flags&2))abi=3;if(sync){p->recorded=46;p->flags|=1;gm_input_callback(w,0x3c0,&state,(GM_U32)p,0);}return fault(2);}
GM_U32 waveInStart(GM_U32 w){if(w!=77)abi=4;return fault(3);}
GM_U32 waveInReset(GM_U32 w){if(w!=77)abi=5;return fault(4);}
GM_U32 waveInUnprepareHeader(GM_U32 w,GM_PCM_HEADER*p,GM_U32 n){if(w!=77||n!=32)abi=6;p->flags&=~2u;return fault(5);}
GM_U32 waveInClose(GM_U32 w){if(w!=77)abi=7;return fault(6);}
void Entry(void){GM_U32 i;gm_input_init(&state);for(i=0;i<7;i++)counts[i]=0;fail=nth=sync=nohandle=abi=0;err=31;out=(void*)1;samples=99;}
GM_U32 Open(GM_U32 rate,GM_U32 epoch,GM_U32 now){return gm_input_open(&state,&gm_input_ce_api,epoch,rate,now);}
GM_U32 Start(GM_U32 epoch,GM_U32 now){return gm_input_start(&state,epoch,now);}
GM_U32 Poll(GM_U32 now){return gm_input_poll(&state,now);}
GM_U32 Has(void){return gm_input_has(&state);}
GM_U32 Get(GM_U32 now){out=(void*)1;samples=99;return gm_input_get(&state,&out,&samples,now);}
GM_U32 Return(GM_U32 p){return gm_input_return(&state,(void*)p);}
GM_U32 Stop(void){return gm_input_stop(&state);}
GM_U32 Close(void){return gm_input_close(&state);}
void Revoke(void){gm_input_revoke(&state);}
GM_U32 Phase(void){return state.phase;}
GM_U32 Borrow(void){return state.borrowed;}
GM_U32 Wave(void){return state.wave;}
GM_U32 Error(void){return state.error;}
GM_U32 Cause(void){return state.cause_error;}
GM_U32 Slot(GM_U32 i){return state.buffers[i].phase;}
GM_U32 Data(GM_U32 i){return (GM_U32)state.buffers[i].bytes;}
void Done(GM_U32 i,GM_U32 n,GM_U32 wave,GM_U32 event){GM_INPUT_BUFFER*b=&state.buffers[i];b->header.recorded=n;b->header.flags|=1;gm_input_callback(wave,event,&state,(GM_U32)&b->header,0);}
void Foreign(void){gm_input_callback(77,0x3c0,&state,1,0);}
void Fault(GM_U32 op,GM_U32 occurrence){fail=op;nth=occurrence;}
void Sync(void){sync=1;}
void Missing(void){nohandle=1;}
GM_U32 Clock(void){return clock_now;}
GM_U32 Bind(void){gm_speech_input_init(&input);clock_now=0;return gm_speech_input_bind(&input,&gm_input_ce_api,9,Clock);}
GM_U32 Rebind(void){return gm_speech_input_bind(&input,&gm_input_ce_api,9,Clock);}
GM_U32 Table(void){return (GM_U32)input.table;}
GM_U32 Input(void){return (GM_U32)&input;}
GM_U32 SdkOpen(GM_U32 rate){return ((GM_U32(*)(void*,GM_U32))input.table[2])((void*)input.table[1],rate);}
GM_U32 SdkOp(GM_U32 i){return ((GM_U32(*)(void*))input.table[i])((void*)input.table[1]);}
GM_U32 SdkGet(void){out=(void*)1;samples=99;return ((GM_U32(*)(void*,const void**,GM_U32*))input.table[5])((void*)input.table[1],&out,&samples);}
GM_U32 SdkReturn(GM_U32 p){return ((GM_U32(*)(void*,const void*))input.table[6])((void*)input.table[1],(void*)p);}
void SdkDone(void){GM_INPUT_BUFFER*b=&input.capture.buffers[0];b->header.recorded=2200;b->header.flags|=1;gm_input_callback(77,0x3c0,&input.capture,(GM_U32)&b->header,0);}
void SdkRevoke(void){gm_speech_input_revoke(&input);}
GM_U32 BridgeAttach(void){GM_U32 i;for(i=0;i<sizeof bridge_engine;i++)((GM_U8*)&bridge_engine)[i]=0;return gm_speech_input_sdk_attach(&input,&bridge_engine);}
GM_U32 BridgeRelease(void){return gm_speech_input_sdk_release(&input);}
GM_U32 BridgeOp(GM_U32 i,GM_U32 token){return ((GM_U32(*)(void*))input.table[i])((void*)token);}
GM_U32 BridgeOpen(GM_U32 token,GM_U32 rate){return ((GM_U32(*)(void*,GM_U32))input.table[2])((void*)token,rate);}
void BridgeLive(GM_U32 root){bridge_engine.root=root;}
GM_U32 BridgeToken(void){return (GM_U32)input.sdk_token;}
GM_U32 BridgePhase(void){return input.capture.phase;}
GM_U32 BridgeError(void){return input.capture.error;}
void FixtureBridgeReset(void){gm_input_sdk_owner=0;}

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
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for address,raw in sections:cpu.mem_write(address,raw)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for r,a in zip(regs,args):cpu.reg_write(r,a&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ff00);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(symbols[name],0x8fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,'Incomplete call '+name
 return cpu.reg_read(UC_ARM_REG_R0)
def scalar(name):return struct.unpack('<I',cpu.mem_read(symbols[name],4))[0]
def counts():return struct.unpack('<7I',cpu.mem_read(symbols['counts'],28))
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
def opened(start=0,rate=16000):
 call('Entry');assert call('Open',rate,9,start)==0;assert call('Start',9,start)==0
def cleared():return scalar('out')==0 and scalar('samples')==0
for rate in (8000,16000,22000,44100,48000):
 call('Entry');check('open rate '+str(rate),call('Open',rate,9,0)==0 and call('Phase')==2)
 check('mapper mono 16bit format '+str(rate),bytes(cpu.mem_read(symbols['format'],18))==struct.pack('<HHIIHHH',1,1,rate,rate*2,2,16,0) and scalar('device')==0xffffffff)
 check('open prepares fixed eight buffers '+str(rate),counts()==(1,8,0,0,0,0,0) and scalar('abi')==0)
 check('close unstarted buffers '+str(rate),call('Close')==0 and counts()==(1,8,0,0,0,8,1))
for rate,epoch in ((7999,9),(48001,9),(16000,0)):
 call('Entry');check('invalid format or lease '+str((rate,epoch)),call('Open',rate,epoch,0)==3 and not any(counts()))
call('Entry');call('Open',16000,9,0);before=counts()
check('mismatched epoch never queues',call('Start',8,0)==2 and counts()==before)
call('Revoke');check('revoked lease never starts',call('Start',9,0)==2 and counts()==before);call('Close')
opened();check('start queues eight headers once',counts()==(1,8,8,1,0,0,0))
before=counts();check('singleton open and start refused',call('Open',16000,9,0)==4 and call('Start',9,0)==4 and counts()==before)
check('empty capture clears stale outputs',call('Has')==0 and call('Get',1)==4 and cleared())
call('Foreign');call('Done',0,2200,99,0x3c0);check('foreign wave ignored',call('Has')==0)
call('Done',0,2200,77,0x3bf);check('wrong event ignored',call('Has')==0)
call('Done',1,2200,77,0x3c0);check('later completion cannot reorder PCM',call('Has')==0 and call('Get',2)==4 and cleared())
call('Done',0,2200,77,0x3c0);ptr=call('Data',0);cpu.mem_write(ptr,bytes([0xa5])*2200)
check('borrow one actual completed frame',call('Get',3)==0 and scalar('out')==ptr and scalar('samples')==1100 and call('Borrow')==1)
before=counts();check('borrowed lease cannot be overwritten',call('Get',4)==4 and cleared() and call('Has')==0 and counts()==before)
check('foreign pointer cannot requeue',call('Return',ptr+2)==3 and call('Borrow')==1 and counts()==before)
check('close cannot invalidate borrowed memory',call('Close')==4 and counts()==before and bytes(cpu.mem_read(ptr,2200))==bytes([0xa5])*2200)
check('exact pointer requeues once',call('Return',ptr)==0 and counts()[2]==9 and call('Borrow')==0)
check('repeated return refused',call('Return',ptr)==3 and counts()[2]==9)
check('next queued frame available',call('Get',5)==0 and scalar('out')==call('Data',1));call('Return',scalar('out'))
check('clean shutdown ABI',call('Close')==0 and counts()[4:]==(1,8,1) and scalar('abi')==0)
before=counts();check('idempotent shutdown',call('Close')==0 and counts()==before)
for n in (0,2,22,2198,2200):
 opened();call('Done',0,n,77,0x3c0)
 check('recorded bytes converted to samples '+str(n),call('Get',1)==0 and scalar('samples')==n//2 and scalar('out')==call('Data',0))
 call('Return',scalar('out'));call('Close')
for n in (1,2199,2201,0xffffffff):
 opened();call('Done',0,n,77,0x3c0);before=counts()
 check('malformed recorded length quarantined '+str(n),call('Get',1)==7 and cleared() and call('Phase')==5 and counts()==before)
 check('malformed no automatic reuse '+str(n),call('Start',9,2)==4 and call('Has')==0);call('Close')
for start in (0,0xfffff000):
 opened(start);check('stall before deadline '+str(start),call('Poll',(start+4999)&0xffffffff)==0)
 check('stall at deadline '+str(start),call('Get',(start+5000)&0xffffffff)==7 and cleared() and call('Error')==1460)
 check('stall explicit cleanup '+str(start),call('Close')==0 and call('Cause')==1460)
opened();call('Done',0,2,77,0x3c0);call('Get',4000);ptr=scalar('out')
check('held frame stall preserves lease',call('Poll',9000)==7 and call('Borrow')==1 and call('Close')==4)
before=counts();check('release unknown never requeues',call('Return',ptr)==0 and counts()==before);call('Close')
opened();call('Done',0,2,77,0x3c0);call('Get',1);ptr=scalar('out');call('Revoke');before=counts()
check('revoked capture clears outputs',call('Get',2)==2 and cleared() and call('Has')==0)
check('revoked return releases without driver submission',call('Return',ptr)==0 and counts()==before);call('Close')
opened();call('Done',0,2,77,0x3c0);call('Get',1);ptr=scalar('out')
check('stop retains borrowed PCM',call('Stop')==0 and call('Borrow')==1 and call('Start',9,2)==4)
check('stopped return releases without requeue',call('Return',ptr)==0 and counts()[2]==8)
check('restart requeues prepared ring',call('Start',9,3)==0 and counts()[2]==16);call('Close')
opened();call('Done',0,2,77,0x3c0);call('Get',1);call('Return',scalar('out'));call('Stop');call('Start',9,2);call('Done',0,2,77,0x3c0)
check('restart resets submission-order cursor',call('Get',3)==0 and scalar('out')==call('Data',0));call('Return',scalar('out'));call('Close')
for op in range(1,8):
 call('Entry')
 if op<=2:
  call('Fault',op,0);result=call('Open',16000,9,0)
 else:
  call('Open',16000,9,0)
  if op in (3,4):call('Fault',op,0);result=call('Start',9,0)
  else:call('Start',9,0);call('Fault',op,0);result=call('Close')
 check('wave API failure retains owner '+str(op),result==7 and call('Phase')==5 and call('Wave')==77 and call('Cause')==31)
 before=counts();check('wave API failure cannot reopen '+str(op),call('Open',16000,9,1)==4 and call('Start',9,1)==4 and call('Get',1)==7 and cleared() and counts()==before)
 call('Fault',0,0);check('explicit fault cleanup '+str(op),call('Close')==0 and call('Wave')==0)
call('Entry');call('Fault',2,4);call('Open',16000,9,0);call('Fault',0,0)
check('reset cannot cure uncertain preparation',call('Stop')==0 and call('Phase')==5 and call('Start',9,1)==4)
check('uncertain preparation requires full cleanup',call('Close')==0 and call('Open',16000,9,2)==0);call('Close')
for n in (1,4,8):
 call('Entry');call('Fault',2,n);check('partial preparation failure '+str(n),call('Open',16000,9,0)==7 and counts()[1]==n)
 call('Fault',0,0);check('partial preparation cleanup '+str(n),call('Close')==0 and counts()[5]==n)
 call('Entry');call('Open',16000,9,0);call('Fault',3,n);check('partial queue failure '+str(n),call('Start',9,0)==7 and counts()[2]==n)
 call('Fault',0,0);check('partial queue cleanup '+str(n),call('Close')==0 and counts()[5]==8)
call('Entry');call('Missing');check('missing native handle stays unknown',call('Open',16000,9,0)==7 and call('Close')==7 and counts()==(1,0,0,0,0,0,0))
call('Entry');call('Open',16000,9,0);call('Sync');check('callback during queue does not vanish',call('Start',9,0)==0 and call('Get',1)==0 and scalar('samples')==23);call('Return',scalar('out'));call('Close')
call('Entry');call('Open',16000,9,0);call('Sync');call('Fault',3,1)
check('synchronous callback cannot mask failed submission',call('Start',9,0)==7 and call('Get',1)==7 and cleared());call('Fault',0,0);call('Close')
opened();call('Done',0,2200,77,0x3c0);call('Get',1);ptr=scalar('out');call('Fault',3,9)
check('failed frame requeue becomes unknown',call('Return',ptr)==7 and call('Phase')==5 and call('Slot',0)==5 and call('Borrow')==0)
call('Fault',0,0);call('Close')
# Three complete ring cycles demonstrate bounded reuse and stable ordering.
opened()
for cycle in range(3):
 for i in range(8):
  call('Done',i,2200,77,0x3c0);ptr=call('Data',i);payload=bytes([cycle*8+i])*2200;cpu.mem_write(ptr,payload)
  check('ordered bounded frame '+str((cycle,i)),call('Get',100+cycle*100+i)==0 and scalar('out')==ptr and scalar('samples')==1100)
  check('stable held bytes '+str((cycle,i)),bytes(cpu.mem_read(ptr,2200))==payload)
  check('ring frame requeue '+str((cycle,i)),call('Return',ptr)==0)
check('bounded cycles cleanup',call('Close')==0 and counts()[2]==32 and scalar('abi')==0)
call('Entry');check('SDK table binding before initialization',call('Bind')==0)
table=struct.unpack('<9I',cpu.mem_read(call('Table'),36))
check('SDK table size context and seven functions',table[0]==36 and table[1]==call('Input') and all(table[2:]))
before=counts();check('published table cannot rebind',call('Rebind')==4 and counts()==before)
check('SDK open callback rate and owner ABI',call('SdkOpen',16000)==0)
check('SDK start callback ABI',call('SdkOp',4)==0)
check('SDK empty get succeeds with no frame and cleared outputs',call('SdkGet')==0 and cleared())
call('SdkDone');check('SDK has callback reports completed frame',call('SdkOp',7)==1)
check('SDK get data then sample count ABI',call('SdkGet')==0 and scalar('out')!=0 and scalar('samples')==1100)
ptr=scalar('out');before=counts();check('SDK return preserves exact buffer argument',call('SdkReturn',ptr+2)==1 and counts()==before)
check('SDK duplicate get retains outstanding frame lease',call('SdkGet')==1 and cleared() and counts()==before)
call('SdkRevoke');check('SDK revoked get clears outputs',call('SdkGet')==1 and cleared())
check('SDK revoked return releases without requeue',call('SdkReturn',ptr)==0 and counts()==before)
check('SDK stop and close after revoke',call('SdkOp',8)==0 and call('SdkOp',3)==0 and scalar('abi')==0)
before=counts();check('SDK revoked open cannot reclaim hardware',call('SdkOpen',16000)==1 and counts()==before)
# Execute the actual SDK constructor against the maintained compiled callbacks.
import pefile
sdk=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll'
sdk_pe=pefile.PE(str(sdk));sdk_image=sdk_pe.get_memory_mapped_image();sdk_base=sdk_pe.OPTIONAL_HEADER.ImageBase
cpu.mem_map(sdk_base,(len(sdk_image)+4095)&~4095);cpu.mem_write(sdk_base,sdk_image)
def sdk_init_fixture(u,pc,size,unused):
 u.reg_write(UC_ARM_REG_R0,0);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
for pc in (0x100091a0,0x10009208):cpu.hook_add(UC_HOOK_CODE,sdk_init_fixture,begin=pc,end=pc)
symbols['OriginalSdkOpen']=0x10021500;symbols['OriginalSdkClose']=0x100215a8;symbols['OriginalSdkStart']=0x10021724
symbols['OriginalSdkRead']=0x10021620
symbols['OriginalSdkReturn']=0x100216f8
object_address=0x710000;token=0x1006aae8;foreign=0x710100
for rate in (8000,16000,22000):
 call('FixtureBridgeReset');call('Entry');check('SDK bridge bind '+str(rate),call('Bind')==0 and call('BridgeAttach')==0)
 check('duplicate SDK bridge attachment refused '+str(rate),call('BridgeAttach')==4)
 table=struct.unpack('<9I',cpu.mem_read(call('Table'),36));cpu.mem_write(object_address,bytes(64));cpu.mem_write(token,bytes(4));cpu.mem_write(foreign,bytes(4))
 cpu.mem_write(0x71ff00,struct.pack('<6I',table[4],table[8],table[5],table[6],table[7],table[1]))
 check('original SDK opens maintained wave owner '+str(rate),call('OriginalSdkOpen',object_address,rate,table[2],table[3])==0 and counts()==(1,8,0,0,0,0,0))
 check('SDK internal slot owns maintained input '+str(rate),call('BridgeToken')==token and struct.unpack('<I',cpu.mem_read(token,4))[0]==call('Input') and scalar('abi')==0)
 before_counts=counts();check('SDK foreign slot and duplicate open cannot acquire '+str(rate),call('BridgeOpen',foreign,rate)==1 and call('BridgeOpen',token,rate)==1 and counts()==before_counts)
 check('SDK attachment release refused while armed '+str(rate),call('BridgeRelease')==4)
 check('original SDK starts maintained input '+str(rate),call('OriginalSdkStart',object_address)==0 and counts()[2:4]==(8,1))
 read_out=0x711000;read_length=0x711004;read_unused=0x711008;read_end=0x71100c
 cpu.mem_write(0x71ff00,struct.pack('<I',read_end));cpu.mem_write(read_out,bytes([255])*16)
 check('original SDK read accepts empty ring '+str(rate),call('OriginalSdkRead',object_address,read_out,read_length,read_unused)==0 and bytes(cpu.mem_read(read_out,16))==bytes(16))
 call('SdkDone');cpu.mem_write(0x71ff00,struct.pack('<I',read_end))
 check('original SDK read receives owned frame bytes '+str(rate),call('OriginalSdkRead',object_address,read_out,read_length,read_unused)==0 and struct.unpack('<I',cpu.mem_read(read_length,4))[0]==2200 and struct.unpack('<I',cpu.mem_read(read_out,4))[0]!=0 and struct.unpack('<I',cpu.mem_read(read_end,4))[0]==0)
 frame=struct.unpack('<I',cpu.mem_read(read_out,4))[0]
 check('SDK read lease returns through maintained callback '+str(rate),call('OriginalSdkReturn',object_address,frame)==0 and counts()[2]==9)
 check('foreign lifecycle slot refused '+str(rate),call('BridgeOp',8,foreign)==1)
 call('SdkRevoke');check('original SDK closes revoked maintained input '+str(rate),call('OriginalSdkClose',object_address)==0 and call('BridgePhase')==0 and struct.unpack('<I',cpu.mem_read(token,4))[0]==0)
 before_counts=counts();check('SDK repeated close performs no driver mutation '+str(rate),call('BridgeOp',3,token)==0 and counts()==before_counts)
 call('BridgeLive',88);check('SDK live engine blocks owner release '+str(rate),call('BridgeRelease')==4)
 call('BridgeLive',0);check('fully released SDK attachment can detach '+str(rate),call('BridgeRelease')==0)
# A driver error must leave an ambiguous capture and attachment, never success.
call('FixtureBridgeReset');call('Entry');call('Bind');call('BridgeAttach');call('Fault',1,0)
table=struct.unpack('<9I',cpu.mem_read(call('Table'),36));cpu.mem_write(object_address,bytes(64));cpu.mem_write(token,bytes(4));cpu.mem_write(0x71ff00,struct.pack('<6I',table[4],table[8],table[5],table[6],table[7],table[1]))
check('original SDK driver refusal maps retained error',call('OriginalSdkOpen',object_address,16000,table[2],table[3])==0x87602001 and call('BridgeError')==31 and call('BridgePhase')==5)
check('failed acquisition never publishes token',struct.unpack('<I',cpu.mem_read(token,4))[0]==0)
call('SdkRevoke');check('ambiguous driver acquisition retains SDK attachment',call('BridgeRelease')==4)
files=['runtime/pcm-in.h','runtime/pcm-in.c','runtime/pcm-in-ce.c','runtime/speech-input.h','runtime/speech-input.c','runtime/pcm-out.h','runtime/speech-use.h','runtime/protocol.h','runtime/speech-engine.h','runtime/speech-assets.h']
original=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/audioin.dll'
evidence=ROOT/'analysis/bluetooth-re/speech-input-contract-validation.json'
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'sourceFilesSHA256':{p:hashlib.sha256((HERE/p).read_bytes()).hexdigest() for p in files},
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'originalSdkSHA256':hashlib.sha256(sdk.read_bytes()).hexdigest(),
 'originalSdkConstructorChainedToMaintainedCallbacks':True,
 'originalSdkReadChainedToMaintainedCallbacks':True,
 'originalAudioInSHA256':hashlib.sha256(original.read_bytes()).hexdigest(),
 'originalContractSHA256':hashlib.sha256(evidence.read_bytes()).hexdigest(),
 'scope':'Production ARM fixed capture ring and CE binding with fixture wave APIs; original SDK constructor/close/start/read/return chained to maintained input callbacks with fixture object initialization/wave APIs, including empty-ring retry and exact owned frame byte counts; original input ABI evidence referenced separately.',
 'nativeDriverValidated':False,'engineIntegrated':False,'hardwareArbitrationReady':False,'physicalReadiness':False}
assert json.loads(evidence.read_text())['passed']
OUT=HERE.parent/'GMarket-replacement-v1-candidate';OUT.mkdir(exist_ok=True)
(OUT/'pcm-in-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'caseCount':len(cases),'physicalReadiness':False}))
