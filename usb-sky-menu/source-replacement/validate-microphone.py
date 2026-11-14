"""Run the production PCM gain/meter core as ARM, with independent PCM oracle.
Does not establish a capture backend, transport, UI or physical microphone proof.
"""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/microphone-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/microphone.c"
GM_MICROPHONE state;GM_MIC_METER view;GM_U8 pcm[2200];
void Entry(void){gm_mic_init(&state);}
GM_U32 Activate(GM_U32 source,GM_U32 epoch){return gm_mic_activate(&state,source,epoch);}
GM_U32 Gain(GM_U32 gain){return gm_mic_gain(&state,gain);}
void Stop(void){gm_mic_stop(&state);}
GM_U32 Process(GM_U32 source,GM_U32 epoch,GM_U32 sequence,GM_U32 n,GM_U32 captured,GM_U32 now){return gm_mic_process(&state,source,epoch,sequence,pcm,n,captured,now);}
GM_U32 Meter(GM_U32 now){return gm_mic_meter(&state,now,&view);}
GM_U32 StateBytes(void){return sizeof state;}
GM_U32 Nulls(void){GM_U32 e=0;e|=gm_mic_activate(0,1,1)!=GM_INVALID;e|=gm_mic_gain(0,256)!=GM_INVALID;e|=gm_mic_meter(0,0,&view)!=GM_INVALID;e|=gm_mic_meter(&state,0,0)!=GM_INVALID;e|=gm_mic_process(0,1,1,1,pcm,1,0,0)!=GM_INVALID;e|=gm_mic_process(&state,1,1,1,0,1,0,0)!=GM_INVALID;gm_mic_init(0);gm_mic_stop(0);return e;}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 r=subprocess.run(args,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')])
run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for address,raw in sections:cpu.mem_write(address,raw)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.mem_write(0x71ff00,struct.pack('<'+'I'*len(args[4:]),*(v&0xffffffff for v in args[4:])))
 cpu.reg_write(UC_ARM_REG_SP,0x71ff00);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(symbols[name],0x8fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,'incomplete ARM call '+name
 return cpu.reg_read(UC_ARM_REG_R0)
cases=[];sample_count=0
def check(name,ok):
 assert ok,name
 cases.append(name)
def state():return bytes(cpu.mem_read(symbols['state'],call('StateBytes')))
def meter():return struct.unpack('<11I',cpu.mem_read(symbols['view'],44))
def reset(source=1,epoch=1):
 call('Entry');assert call('Activate',source,epoch)==0
def refused(name,*args,expected=8):
 before=state();data=bytes(cpu.mem_read(symbols['pcm'],2200))
 check(name,call('Process',*args)==expected and state()==before and bytes(cpu.mem_read(symbols['pcm'],2200))==data)
def frame(values,gain,source=1,epoch=1,sequence=1,captured=100,now=100):
 global sample_count
 assert call('Gain',gain)==0
 raw=struct.pack('<'+'h'*len(values),*values);padding=b'\xa5'*(2200-len(raw));cpu.mem_write(symbols['pcm'],raw+padding)
 assert call('Process',source,epoch,sequence,len(values),captured,now)==0
 # Independent floating-point reference is exact here: PCM*Q8 fits 25 bits.
 scaled=[int(v*(gain/256.0)) for v in values]
 expected=[min(32767,max(-32768,v)) for v in scaled]
 actual=struct.unpack('<'+'h'*len(values),cpu.mem_read(symbols['pcm'],len(raw)))
 assert list(actual)==expected,(gain,sequence)
 assert bytes(cpu.mem_read(symbols['pcm']+len(raw),len(padding)))==padding
 assert call('Meter',now)==0
 assert meter()==(source,epoch,sequence,gain,max(map(abs,values)),max(map(abs,expected)),sum(map(abs,expected))//len(values),sum(v<-32768 or v>32767 for v in scaled),len(values),captured,1)
 sample_count+=len(values)
call('Entry');check('null arguments',call('Nulls')==0)
check('no initial movement',call('Meter',0)==2 and meter()==(0,)*11)
for source,epoch in ((0,1),(4,1),(1,0)):
 before=state();check('invalid activation '+str((source,epoch)),call('Activate',source,epoch)==3 and state()==before)
reset();before=state();check('active source requires stop before switching',call('Activate',2,2)==4 and state()==before)
for gain in (0,63,1025,0xffffffff):
 before=state();check('invalid gain '+str(gain),call('Gain',gain)==3 and state()==before)
# All 65,536 signed PCM values at unity and both gain boundaries, in real frames.
values=list(range(-32768,32768))
for gain in (64,256,1024):
 reset()
 for seq,offset in enumerate(range(0,len(values),1100),1):frame(values[offset:offset+1100],gain,sequence=seq,captured=seq*10,now=seq*10)
 check('every signed PCM16 value at gain '+str(gain),True)
rng=random.Random(0x415a4552)
for source in (1,2,3):
 reset(source)
 for seq in range(1,65):
  n=rng.randint(1,1100);gain=rng.randint(64,1024)
  frame([rng.randint(-32768,32767) for _ in range(n)],gain,source=source,sequence=seq,captured=seq*100,now=seq*100+rng.randint(0,250))
 check('random frames and meters source '+str(source),True)
reset();frame([0]*1100,256)
check('real silence is valid fresh audio',meter()[4:8]==(0,0,0,0))
check('freshness inclusive boundary',call('Meter',350)==0)
check('stale input clears all levels',call('Meter',351)==2 and meter()==(0,)*11)
for args in ((2,1,2,1,101,101),(1,2,2,1,101,101),(1,1,1,1,101,101),(1,1,0xffffffff,1,0,251),(1,1,2,1,102,101),(1,1,2,1,99,101)):
 refused('wrong source epoch replay or time '+str(args),*args)
for n,seq in ((0,2),(1101,2),(0xffffffff,2),(1,0)):
 refused('invalid bounds '+str((n,seq)),1,1,seq,n,101,101,expected=3)
check('gain change invalidates old meter',call('Gain',512)==0 and call('Meter',101)==2 and meter()==(0,)*11)
refused('gain change does not reset capture chronology',1,1,2,1,99,101)
frame([-32768,-8193,-1,0,1,8192,32767],1024,sequence=2,captured=101,now=101)
check('clipping counted separately from peak',meter()[7]==4)
call('Stop');check('stop clears meter',call('Meter',101)==2 and meter()==(0,)*11)
refused('stopped source cannot supply frames',1,1,3,1,102,102)
for epoch in (0,1):check('old epoch cannot restart '+str(epoch),call('Activate',2,epoch)==(3 if not epoch else 8))
check('handover activates new epoch',call('Activate',2,2)==0)
refused('late old source after handover',1,1,3,1,102,102)
frame([321,-123],512,source=2,epoch=2,sequence=1,captured=102,now=102)
reset();frame([11,-11],256,sequence=1,captured=0xfffffff0,now=0xfffffff0)
frame([12,-12],256,sequence=2,captured=16,now=32)
check('local tick rollover preserves fresh audio',call('Meter',266)==0 and call('Meter',267)==2)
reset();frame([1],256,sequence=0xffffffff)
refused('sequence exhaustion requires new session',1,1,1,1,101,101)
call('Stop');check('new epoch permits sequence reset',call('Activate',3,2)==0)
frame([1],256,source=3,epoch=2,sequence=1,captured=101,now=101)
call('Stop');check('final epoch activation',call('Activate',3,0xffffffff)==0)
call('Stop');check('epoch exhaustion rejects wrap',call('Activate',1,1)==8)
files=['runtime/microphone.h','runtime/microphone.c','runtime/protocol.h']
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'samplesCompared':sample_count,'cases':cases,
 'sourceFilesSHA256':{p:hashlib.sha256((HERE/p).read_bytes()).hexdigest() for p in files},
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Actual production ARM software gain and meter; all PCM16 values at unity/min/max gain, randomized frames, source epoch/sequence handover, stale input, clipping and tick rollover. No capture, phone transport or settings UI integration proven.',
 'nativeDriverValidated':False,'phoneStreamingValidated':False,'settingsIntegrated':False,'physicalReadiness':False}
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','samplesCompared','settingsIntegrated','physicalReadiness')}))
