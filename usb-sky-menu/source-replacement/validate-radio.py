"""Actual production ARM radio module plus original LibRadio execution evidence."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR
BUILD=HERE/'build/radio-tests';BUILD.mkdir(parents=True,exist_ok=True)
code=r'''
#include "../../runtime/radio.c"
#include "../../runtime/bootstrap.c"
#include "../../runtime/status-init.c"
GM_RADIO radio;GM_BOOT boot;GM_STATUS_INIT init;GM_U8 packet[257];GM_U32 length,ticket,now;
void Entry(void){}
void Reset(void){gm_radio_reset(&radio);gm_boot_reset(&boot);gm_init_reset(&init);now=100;}
void Prepare(void){GM_U8 p[8]={0xe0,1,0x13};GM_U32 n,t;
 gm_boot_attach(&boot,0,5000);gm_boot_next(&boot,p,&n,&t);gm_boot_written(&boot,boot.epoch,t,1,n,0);
 p[0]=0xe0;p[1]=1;p[2]=0x13;gm_boot_receive(&boot,p,3);p[1]=2;p[2]=0x12;p[3]=1;gm_boot_receive(&boot,p,4);
 gm_boot_next(&boot,p,&n,&t);gm_boot_written(&boot,boot.epoch,t,1,n,0);gm_init_begin(&init,0,5000);
 while(gm_init_next(&init,p,&n,&t))gm_init_written(&init,init.epoch,t,1,n,0);
}
GM_U32 Attach(GM_U32 epoch){return gm_radio_attach(&radio,epoch);}
GM_U32 Begin(GM_U32 band,GM_U32 exclusive,GM_U32 transport){return gm_radio_begin(&radio,&boot,&init,transport,exclusive,band,now);}
GM_U32 Next(void){return gm_radio_next(&radio,packet,&length,&ticket);}
GM_U32 Written(GM_U32 result,GM_U32 actual,GM_U32 epoch,GM_U32 t){return gm_radio_written(&radio,epoch,t,result,actual,112,now);}
GM_U32 Receive(GM_U32 n){return gm_radio_receive(&radio,packet,n,now);}
GM_U32 Request(GM_U32 operation,int argument){return gm_radio_request(&radio,operation,argument,now,packet,&length,&ticket);}
void Tick(GM_U32 at){now=at;gm_radio_tick(&radio,now);}
GM_U32 Refresh(void){return gm_radio_refresh(&radio,now,packet,&length,&ticket);}
GM_U32 Capable(void){return gm_radio_capable(&radio,now);}
GM_U32 Value(GM_U32 index){return index==0?radio.phase:index==1?radio.epoch:index==2?radio.result:index==3?radio.revision:index==4?radio.frequency:index==5?radio.authority_valid:index==6?radio.basic_valid:index==7?radio.preset_valid:index==8?radio.pending:index>=10&&index<16?radio.presets[index-10]:index==20?radio.refreshes:index==21?radio.exclusive:radio.written;}
void Revoke(void){gm_radio_revoke(&radio,5);}void End(void){gm_radio_end(&radio,0);}void Disconnect(void){gm_radio_disconnect(&radio);}
void Fault(GM_U32 value){if(value==1)boot.seen_ready=0;else if(value==2)boot.seen_acc=0;else if(value==3)init.submitted=2;else if(value==4)init.phase=GM_INIT_UNKNOWN;else if(value==5)boot.phase=GM_BOOT_WAITING;}
'''
(BUILD/'harness.c').write_text(code);(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fshort-wchar','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],[str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]):
 r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,data in sections:cpu.mem_write(a,data)
def call(name,*args):
 for reg,arg in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[name],0x8fff0,count=300000);return cpu.reg_read(UC_ARM_REG_R0)
def word(name):return struct.unpack('<I',cpu.mem_read(symbols[name],4))[0]
def value(n):return call('Value',n)
cases=[];production_startups={};production_presets={}
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
def receive(data):cpu.mem_write(symbols['packet'],bytes(data));return call('Receive',len(data))
def packet():return bytes(cpu.mem_read(symbols['packet'],word('length')))
def submit(result=5,actual=None,epoch=None,ticket=None):return call('Written',result,word('length') if actual is None else actual,value(1) if epoch is None else epoch,word('ticket') if ticket is None else ticket)
def startup(band):
 production_startups[band]=[]
 call('Reset');call('Prepare');check('actual transport attach',call('Attach',1)==0);check('source alone does not grant writes',call('Capable')==0);check('mode writes require source event',call('Begin',band,1,1)==2);check('early genuine source observation',receive(bytes.fromhex('e0051471000000'))==0);check(f'begin {band}',call('Begin',band,1,1)==1)
 for expected in (bytes([band,1,0x60]),bytes([band,3,0x64,0,0]),bytes([band,2,0x49,band]),bytes([band,2,0x4a,band])):
  check('next packet '+expected.hex(),call('Next')==0 and packet()==expected);production_startups[band].append(packet().hex());n,t=word('length'),word('ticket');check('one inflight ticket',call('Next')==4);check('driver submission not feature readiness',call('Written',5,n,value(1),t)==5 and call('Capable')==0)
def status(band):return bytes([band,16,0x59,band,20,0,2])+bytes(11)
def presets(band):return bytes([band,73,0x5a,band,0,1,2,3,4,5,42])+bytes(64)
def ready(band=0x81):
 startup(band);check('fullsourceevent',receive(bytes.fromhex('e0051471000000'))==0);check('basic',receive(status(band))==0);check('preset',receive(presets(band))==0);check('feature ready observations plus submissions',call('Capable')==1 and value(0)==3)
call('Reset');check('no actual boot/status',call('Begin',0x81,1,1)==2)
for fault in range(1,6):
 call('Reset');call('Prepare');call('Fault',fault);check('reject incomplete actual initialization '+str(fault),call('Begin',0x81,1,1)==2)
for band,exclusive,transport in ((0x70,1,1),(0x83,1,1),(0x81,0,1),(0x81,2,1),(0x81,1,0)):
 call('Reset');call('Prepare');check('validate explicit caller context '+str((band,exclusive,transport)),call('Begin',band,exclusive,transport)==3)
for band in (0x71,0x81,0x82):
 ready(band)
 production_presets[band]=list(value(i) for i in range(10,16));check('six presets bounded and decoded',tuple(value(i) for i in range(10,16))==tuple((53+v)*10 if band==0x71 else (1750+v*4+((42>>v)&1))*5 for v in range(6)))
 for operation,argument,expected in ((2,1,bytes([band,2,0x24,0])),(2,-1,bytes([band,2,0x25,0])),(3,1,bytes([band,1,0x27])),(3,-1,bytes([band,1,0x28])),(4,1,bytes([band,2,0x29,1])),(5,6,bytes([band,2,0x2a,6]))):
  check('typed request '+expected.hex(),call('Request',operation,argument)==0 and packet()==expected);n,t=word('length'),word('ticket');check('request serialized',call('Request',operation,argument)==4);check('exact driver write pending',call('Written',5,n,value(1),t)==5 and value(2)==5 and value(8)==2)
  check('readback observation never confirmed',receive(presets(band) if operation==4 else status(band))==0 and value(2)==10 and value(8)==0)
 for operation,argument in ((2,0),(3,2),(4,0),(4,7),(5,-1),(5,256),(1,0x83),(6,1)):
  check('typed argument rejection '+str((operation,argument)),call('Request',operation,argument)==3)
 oldrevision=value(3)
 for n in range(3,75):
  malformed=bytearray(presets(band)[:n]);malformed[1]=n-2;check('short preset '+str((band,n)),receive(malformed)==3 and value(3)==oldrevision)
 for n in range(3,18):
  malformed=bytearray(status(band)[:n]);malformed[1]=n-2;check('short basic '+str((band,n)),receive(malformed)==3 and value(3)==oldrevision)
 check('short authority does not refresh',receive(bytes.fromhex('e0021471'))==2 and value(3)==oldrevision)
 call('Tick',3101);check('authority age never revokes an active coordinator grant',value(21)==1 and value(0)==2 and value(5)==0)
 check('stale observations alone drop capability',call('Capable')==0)
 check('fresh readback restores capability without a new source event',receive(status(band))==0 and receive(presets(band))==0 and call('Capable')==1 and value(0)==3)
ready();check('nothing due right after startup queries',call('Refresh')==2)
call('Tick',1100);check('basic refresh due after 1000ms',call('Refresh')==0 and packet()==bytes([0x81,2,0x49,0x81]));n,t=word('length'),word('ticket')
check('refresh serialized while inflight',call('Refresh')==4 and call('Request',3,1)==4)
check('refresh write completes',call('Written',5,n,value(1),t)==5 and value(20)==1)
check('preset refresh not yet due',call('Refresh')==2)
call('Tick',2100);check('basic before preset when both due',call('Refresh')==0 and packet()[2]==0x49);submit()
check('preset refresh due after 2000ms',call('Refresh')==0 and packet()==bytes([0x81,2,0x4a,0x81]));submit()
check('no refresh while a request is pending',receive(status(0x81))==0 and receive(presets(0x81))==0 and call('Request',3,1)==0 and submit()==5 and (call('Tick',3200) or True) and call('Refresh')==4)
ready();call('Tick',1100);call('Refresh');check('failed refresh write is unknown and drops capability',submit(actual=1)==7 and value(0)==4 and call('Capable')==0 and call('Refresh')==2)
ready();call('Revoke');call('Tick',1200);check('no refresh after revoke',call('Refresh')==2)
ready();sustained=True
for at in range(200,20001,100):
 call('Tick',at)
 if call('Refresh')==0:
  q=packet();submit()
  receive(status(0x81) if q[2]==0x49 else presets(0x81))
 sustained=sustained and call('Capable')==1
check('refresh policy sustains capability for 20s without new source events',sustained and value(20)>=25)
call('Tick',20100);check('band request after 5s',call('Request',1,0x71)==0 and submit()==5)
call('Tick',20200);check('band change restarts acquisition window',value(0)==2)
for at in range(20300,21500,100):
 call('Tick',at)
 if call('Refresh')==0:
  q=packet();submit();receive(status(0x71) if q[2]==0x49 else presets(0x71))
check('refreshed readback of new band restores capability',call('Capable')==1 and value(0)==3)
check('band change observed through refreshed readback',value(2)==10 and value(8)==0)
ready();check('stale epoch rejected',call('Request',2,1)==0 and submit(epoch=0)==8);check('short write unknown disables',submit(actual=1)==7 and call('Capable')==0 and value(0)==4)
ready();check('pending command starts',call('Request',3,1)==0 and submit()==5);call('Tick',2100);check('ACK-only outcome unknown no retry',value(2)==7 and value(8)==0)
ready();check('off revokes capability',receive(bytes.fromhex('e0051571000000'))==1 and call('Capable')==0)
ready();call('Revoke');check('local priority revoke',call('Capable')==0)
ready();call('End');check('mode end drops grant',call('Capable')==0 and value(0)==5 and value(5)==1);check('mode end keeps fresh source for next start',call('Begin',0x82,1,1)==1)
ready();call('Tick',3101);call('End');check('mode end keeps no stale source',call('Begin',0x82,1,1)==2)
for source in (0x81,0x82):
 ready();check(f'radio band source {source:02x} refreshes authority',receive(bytes([0xe0,5,0x14,source,0,0,0]))==0 and call('Capable')==1)
for source in (0x70,0x83,0xa5,0xc9,0x42):
 ready();check(f'non-radio source {source:02x} revokes',receive(bytes([0xe0,5,0x14,source,0,0,0]))==1 and call('Capable')==0 and value(0)==5)
ready();call('Disconnect');check('actual owner disconnect',call('Capable')==0 and value(0)==5);check('new actual attach needs newsource',call('Attach',2)==0 and call('Begin',0x81,1,2)==2);receive(bytes.fromhex('e0051471000000'));check('new begin new epoch',call('Begin',0x81,1,2)==1 and value(1)==2)
ready();check('band selection packet',call('Request',1,0x71)==0 and packet()==bytes.fromhex('710101'));check('band selection invalidates old observations',call('Capable')==0);check('band submitted',submit()==5);check('matching new band basic',receive(status(0x71))==0);check('matching new presets',receive(presets(0x71))==0 and call('Capable')==1)
original_script=ROOT/'analysis/radio-re/verify-original-radio.py';subprocess.run([sys.executable,str(original_script)],check=True,stdout=subprocess.DEVNULL)
original_report=ROOT/'analysis/radio-re/original-radio-arm-validation.json';original=json.loads(original_report.read_text());assert original['passed'] and original['caseCount']==87
for trace in original['traces']:
 if trace['operation']=='modeStart':check('direct original startup packet comparison '+str(trace['band']),production_startups[trace['band']][:2]==trace['packets'])
 elif trace['operation']=='presetDecode':check('direct original preset frequency comparison '+str((trace['band'],trace['declaredApplicationPayloadLength'])),production_presets[trace['band']]==trace['frequencies'])
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'originalARMCaseCount':87,'originalARMReportSHA256':sha(original_report),'scope':'Dedicated production radio foundation ARM contracts, actual bootstrap/status-state evidence, staged submissions, bounded readback, expiry/revoke/disconnect and honest uncorrelated observed outcomes; original serializer/preset parser execution compares packet/frequency expectations. No native transport, physical tuner, full global readiness or audio path acceptance.',
 'sourceFilesSHA256':{str(path.relative_to(HERE)):sha(path) for path in (HERE/'runtime/radio.c',HERE/'runtime/radio.h',HERE/'runtime/bootstrap.c',HERE/'runtime/bootstrap.h',HERE/'runtime/status-init.c',HERE/'runtime/status-init.h',HERE/'runtime/protocol.h')},'producerScriptSHA256':sha(Path(__file__)),'originalSourceFilesSHA256':original['sourceFilesSHA256'],'nativeFeatureTested':False,'physicalHardwareTested':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';OUT.mkdir(exist_ok=True);(OUT/'radio-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases),'originalARMCaseCount':87}))
