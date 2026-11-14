"""Compiled ARM VUI sound-use scheduler and OEM worker retry comparison.
No rendering, microphone or physical sound authority is claimed.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/vui-use-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/vui-use.c"
#include "../../runtime/vui-route.c"
GM_VUI_USE state;GM_U8 packet[258];GM_U32 count,ticket;
void Entry(void){gm_vui_reset(&state);}
GM_U32 Begin(GM_U32 now,GM_U32 current,GM_U32 previous){return gm_vui_begin(&state,now,current,previous);}
GM_U32 End(GM_U32 now){return gm_vui_end(&state,now);}
GM_U32 Next(GM_U32 now){return gm_vui_next(&state,now,packet,&count,&ticket);}
GM_U32 Written(GM_U32 result,GM_U32 actual,GM_U32 error,GM_U32 now){return gm_vui_written(&state,state.epoch,ticket,result,actual,error,now);}
GM_U32 Stale(GM_U32 epoch,GM_U32 id,GM_U32 now){return gm_vui_written(&state,epoch,id,GM_SUBMITTED,4,0,now);}
GM_U32 Receive(GM_U32 n,GM_U32 trusted,GM_U32 now){return gm_vui_receive(&state,packet,n,trusted,now);}
void Tick(GM_U32 now){gm_vui_tick(&state,now);}
void Disconnect(void){gm_vui_disconnect(&state);}
void MaxEpoch(void){state.epoch=0xffffffffu;}
GM_U32 Display(GM_U32 current,GM_U32 previous){return gm_vui_display(&state,current,previous);}
GM_VUI_ROUTE route;GM_U8 captured[6];GM_U32 writes,write_mode,finished,captured_n,reentrant;
GM_U32 Clock(void*context){return finished;}
GM_U32 Transport(void*context,const GM_U8*p,GM_U32 n,GM_U32*actual,GM_U32*error){GM_U32 i;GM_U8 ack[6]={0xeb,4,0x74,0x71,0x81,1};
 writes++;captured_n=n;for(i=0;i<n;i++)captured[i]=p[i];*actual=n;*error=0;
 if(write_mode==1)*actual=n-1;
 if(write_mode==2){*actual=0;*error=55;return GM_UNKNOWN;}
 if(write_mode==3){if(p[0]==0xd0){ack[0]=0xd0;ack[1]=1;ack[2]=p[3]==4?0x14:0x15;n=3;}else n=6;
 gm_vui_route_receive(&route,ack,n,0,1,finished);}
 if(write_mode==4)reentrant=gm_vui_route_drive(&route,finished);
 if(write_mode==5)gm_vui_route_disconnect(&route);
 return GM_SUBMITTED;
}
void RouteReset(void){gm_vui_route_reset(&route);writes=write_mode=finished=captured_n=reentrant=0;}
GM_U32 Attach(void){return gm_vui_route_attach(&route,Transport,Clock,0);}
GM_U32 Seed(GM_U32 current,GM_U32 previous,GM_U32 trusted){return gm_vui_route_display(&route,current,previous,trusted,0);}
GM_U32 RouteReceive(GM_U32 n,GM_U32 display,GM_U32 trusted,GM_U32 now){return gm_vui_route_receive(&route,packet,n,display,trusted,now);}
GM_U32 RouteBegin(GM_U32 now){return gm_vui_route_begin(&route,now);}
GM_U32 RouteEnd(GM_U32 now){return gm_vui_route_end(&route,now);}
GM_U32 Drive(GM_U32 now,GM_U32 complete,GM_U32 mode){finished=complete;write_mode=mode;return gm_vui_route_drive(&route,now);}
void RouteDisconnect(void){gm_vui_route_disconnect(&route);}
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
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(symbols[name],0x8fff0,count=500000);return cpu.reg_read(UC_ARM_REG_R0)
def data(name,n):return bytes(cpu.mem_read(symbols[name],n))


cases=[]
def check(n,ok):assert ok,n;cases.append(n)
def state():return struct.unpack('<17I',data('state',68))
def ack(action,now,trusted=1,n=3):
 packet=bytes((0xeb,4,0x74,0x71,0x81,1)) if action==0 else bytes((0xd0,n-2,0x14 if action==4 else 0x15))+b'\xa5'*(n-3)
 cpu.mem_write(symbols['packet'],packet);return call('Receive',len(packet),trusted,now)
def submit(now):
 assert call('Next',now)==0
 n=struct.unpack('<I',data('count',4))[0];p=data('packet',n)
 assert call('Written',5,n,0,now)==0
 return p
voice=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe';pe=pefile.PE(str(voice));address=pe.OPTIONAL_HEADER.ImageBase;image=pe.get_memory_mapped_image()
vh=Uc(UC_ARCH_ARM,UC_MODE_ARM);vh.mem_map(address,(len(image)+4095)&~4095);vh.mem_write(address,image);vh.mem_map(0x700000,0x100000)
APP=0x700000;CALLBACK=0x750000;packets=[];waits=[];events=[];attempts={0:0,4:0,5:0};schedule={0:1,4:1,5:1};bodies=[]
def wr(a,v):vh.mem_write(a,struct.pack('<I',v))
def rd(a):return struct.unpack('<I',vh.mem_read(a,4))[0]
def hook(u,pc,size,unused):
 if pc==0x49338:
  dst,value,n=[u.reg_read(r) for r in regs[:3]];u.mem_write(dst,bytes([value&255])*n);u.reg_write(UC_ARM_REG_R0,dst)
 elif pc==0x11994:
  p,n=u.reg_read(UC_ARM_REG_R1),u.reg_read(UC_ARM_REG_R2);packet=bytes(u.mem_read(p,n));packets.append(packet);attempts[packet[3] if packet[0]==0xd0 else 0]+=1;u.reg_write(UC_ARM_REG_R0,1)
 elif pc==0x48d54:
  handle,timeout=u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R1)
  if handle in (12,13,14) and timeout==1000:
   action={12:0,13:4,14:5}[handle];waits.append((action,timeout));ok=schedule[action]>0 and attempts[action]>=schedule[action]
   if ok:wr(APP+0x46c,rd(APP+0x46c)|{0:16,4:1,5:2}[action])
   u.reg_write(UC_ARM_REG_R0,0 if ok else 258)
  else:u.reg_write(UC_ARM_REG_R0,0)
 elif pc==0x48cf4:events.append((u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R1)));u.reg_write(UC_ARM_REG_R0,1)
 elif pc==CALLBACK:bodies.append(1);u.reg_write(UC_ARM_REG_R0,0)
 elif pc in (0x11a2c,0x122dc,0x3d2f8,0x3d380,0x49444,0x48d44,0x48d74,0x48d64,0x48db4,0x48da4):u.reg_write(UC_ARM_REG_R0,0)
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
vh.hook_add(UC_HOOK_CODE,hook)
def original(info,start,end,current=1,previous=0):
 packets.clear();waits.clear();events.clear();bodies.clear();attempts.update({0:0,4:0,5:0});schedule.update({0:info,4:start,5:end})
 vh.mem_write(APP,bytes(0x20000))
 for offset,value in ((0x4a8,12),(0x4ac,13),(0x4b0,14),(0x4c0,15),(0x448,8),(0xf2c,CALLBACK)):wr(APP+offset,value)
 vh.mem_write(APP+0x428,bytes((current,previous)))
 vh.reg_write(UC_ARM_REG_R0,APP);vh.reg_write(UC_ARM_REG_SP,0x7eef00);vh.reg_write(UC_ARM_REG_LR,0x7efff0)
 vh.emu_start(0x337b4,0x7efff0,count=500000);check('original VUI worker returns '+str((info,start,end)),vh.reg_read(UC_ARM_REG_PC)==0x7efff0)
 return list(packets),list(waits),vh.reg_read(UC_ARM_REG_R0),len(bodies)
for info in (0,1):
 for start in range(4):
  for end in range(4):
   oem,owaits,result,body=original(info,start,end)
   expected=[b'\xeb\x02\xfe\x64']+([b'\xd0\x04\xfd\x04\x01\x00']*(start or 3)+[b'\xd0\x02\xfd\x05']*(end or 3) if info else [])
   expected_waits=[(0,1000)]+([(4,1000)]*(start or 3)+[(5,1000)]*(end or 3) if info else [])
   check('original info grant release contract '+str((info,start,end)),oem==expected and owaits==expected_waits and result==(0xeb64 if not info else (0 if start and end else 0xfffffff4)) and body==int(bool(info and start)))
   call('Entry');assert call('Begin',0,1,0)==1;sent=[submit(0)];now=0
   if info:
    assert ack(0,1)==0 and state()[0]==2;now=2
    for action,limit in ((4,start),(5,end)):
     if action==5:assert call('End',now)==1
     for attempt in range(1,(limit or 3)+1):
      sent.append(submit(now));assert ack(action,now+1)==0 if limit and attempt==limit else True
      if not limit or attempt!=limit:call('Tick',now+1000)
      now+=1000
     assert state()[0]==((3 if action==4 else 5) if limit else 6)
   else:call('Tick',1000);assert state()[0]==6 and call('End',1001)==2
   check('production byte sequence equals complete original worker '+str((info,start,end)),sent==oem)
for action in (4,5):
 for n in (3,4,7,257):
  packet=bytes((0xd0,n-2,0x14 if action==4 else 0x15))+bytes([0xa5])*(n-3)
  vh.mem_write(APP,bytes(0x20000));wr(APP+0x4ac,13);wr(APP+0x4b0,14);vh.mem_write(0x740000,struct.pack('<3I',0,n,0x741000));vh.mem_write(0x741000,packet);events.clear()
  for reg,value in zip(regs,(APP,0,0,0x740000)):vh.reg_write(reg,value)
  vh.reg_write(UC_ARM_REG_SP,0x7eef00);vh.reg_write(UC_ARM_REG_LR,0x7efff0);vh.emu_start(0x33f58,0x7efff0,count=500000)
  check('original VUI receiver flags '+str((action,n)),vh.reg_read(UC_ARM_REG_PC)==0x7efff0 and rd(APP+0x46c)==(1 if action==4 else 2) and events==[(13 if action==4 else 14,3)])
  call('Entry');call('Begin',0,1,0);submit(0);ack(0,1)
  if action==5:submit(2);ack(4,3);call('End',4)
  submit(5);cpu.mem_write(symbols['packet'],packet);check('production receiver matches '+str((action,n)),call('Receive',n,1,6)==0 and state()[0]==(3 if action==4 else 5))
for current,previous in ((0,255),(255,0),(17,213)):
 oem,_,_,_=original(1,1,1,current,previous);call('Entry');call('Begin',0,current,previous);submit(0);ack(0,1);check('owned display bytes match original '+str((current,previous)),submit(2)==oem[1])
for actual in (4,3):
 call('Entry');call('Begin',0,1,0);call('Next',0);assert ack(0,1)==0;check('early info waits for exact write '+str(actual),call('Written',5,actual,0,2)==(0 if actual==4 else 7) and state()[0]==(2 if actual==4 else 6))
for actual in (6,5):
 call('Entry');call('Begin',0,1,0);submit(0);ack(0,1);call('Next',2);assert ack(4,3)==0;check('early grant respects six-byte write '+str(actual),call('Written',5,actual,0,4)==(0 if actual==6 else 7) and state()[0]==(3 if actual==6 else 6))
call('Entry');call('Begin',0,1,0);before=data('state',68);check('unsolicited VUI event never grants during info',ack(4,1)==2 and data('state',68)==before)
call('Next',0);before=data('state',68);check('untrusted info immutable',ack(0,1,0)==8 and data('state',68)==before)
cpu.mem_write(symbols['packet'],b'\xeb\x01\x74');check('short info cannot borrow missing bytes',call('Receive',3,1,1)==3)
call('Written',5,4,0,2);ack(0,3);call('Next',4);before=data('state',68);check('stale info write cannot complete acquisition',call('Stale',1,1,5)==8 and data('state',68)==before)
cpu.mem_write(symbols['packet'],b'\xd0\x01\x12');check('TTS acknowledgment cannot grant VUI',call('Receive',3,1,5)==2 and state()[0]==2)
call('Disconnect');check('disconnect retains unknown acquiring ownership and blocks release',state()[0]==6 and call('End',6)==2 and call('Next',6)==2)
call('Entry');call('Begin',0,1,0);call('Next',0);call('Tick',6000);check('info transport stall bounded without release packet',state()[0]==6 and call('End',6001)==2)
call('Entry');check('display values bounded before state mutation',call('Begin',0,256,0)==3 and state()[0]==0)
call('MaxEpoch');check('epoch wrap refused',call('Begin',0,1,0)==8)
call('Entry');call('Begin',0xffffff00,1,0);submit(0xffffff00);call('Tick',0x2e7);check('DWORD wrap before info timeout',state()[0]==1);call('Tick',0x2e8);check('DWORD wrap reaches info timeout',state()[0]==6)

# Execute original fresh device-info receiver; event is distinct from display.
for n in (6,7,257):
 packet=bytes((0xeb,n-2,0x74,0x71,0x81,1))+bytes([0xa5])*(n-6)
 vh.mem_write(APP,bytes(0x20000));wr(APP+0x4a8,12);wr(APP+0x468,0x10);vh.mem_write(0x740000,struct.pack('<3I',0,n,0x741000));vh.mem_write(0x741000,packet);events.clear()
 for reg,value in zip(regs,(APP,0,0,0x740000)):vh.reg_write(reg,value)
 vh.reg_write(UC_ARM_REG_SP,0x7eef00);vh.reg_write(UC_ARM_REG_LR,0x7efff0);vh.emu_start(0x33f58,0x7efff0,count=500000)
 check('original device info response '+str(n),vh.reg_read(UC_ARM_REG_PC)==0x7efff0 and rd(APP+0x46c)==16 and events==[(0,2),(12,3),(0,3)])
 call('Entry');call('Begin',0,1,0);submit(0);cpu.mem_write(symbols['packet'],packet)
 check('production bounded owned info response '+str(n),call('Receive',n,1,1)==0 and state()[0]==2 and data('state',68)[64:67]==packet[3:6])
call('Entry');call('Begin',0,1,0);check('display refresh allowed during info',call('Display',17,1)==0);submit(0);ack(0,1)
check('display refreshed after info before first acquisition',call('Display',213,17)==0 and submit(2)==bytes((0xd0,4,0xfd,4,213,17)))
before=data('state',68);check('display frozen for pending acquisition and retries',call('Display',1,0)==4 and data('state',68)==before)
call('Tick',1002);check('retried acquisition retains exact display snapshot',submit(1002)==bytes((0xd0,4,0xfd,4,213,17)))
call('Entry');call('Begin',0,1,0);submit(0);ack(0,1);submit(2);before=data('state',68);check('untrusted grant cannot mutate ownership',ack(4,3,0)==8 and data('state',68)==before)
call('Tick',1002);check('late grant between retries avoids duplicate write',ack(4,1003)==0 and state()[0]==3 and call('Next',1004)==2)
call('End',1005);submit(1005);cpu.mem_write(symbols['packet'],bytes((0xd0,2,0x15)));check('malformed release cannot revoke',call('Receive',3,1,1006)==3 and state()[0]==4)
# Original display receiver advances current/previous even for opaque modes.
for value in (0,2,3,213,255):
 vh.mem_write(APP,bytes(0x20000));vh.mem_write(APP+0x428,bytes((17,1)));packet=bytes((0xe0,2,0x1b,value))
 vh.mem_write(0x740000,struct.pack('<3I',0,4,0x741000));vh.mem_write(0x741000,packet)
 for reg,arg in zip(regs,(APP,0,0,0x740000)):vh.reg_write(reg,arg)
 vh.reg_write(UC_ARM_REG_SP,0x7eef00);vh.reg_write(UC_ARM_REG_LR,0x7efff0);vh.emu_start(0x33f58,0x7efff0,count=500000)
 check('original display pair '+str(value),vh.reg_read(UC_ARM_REG_PC)==0x7efff0 and bytes(vh.mem_read(APP+0x428,2))==bytes((value,17)))
 call('RouteReset');call('Attach');call('Seed',17,1,1);cpu.mem_write(symbols['packet'],packet)
 check('owned route display pair '+str(value),call('RouteReceive',4,1,1,1)==0 and struct.unpack('<2I',data('route',104)[84:92])==(value,17))
def route_state():return struct.unpack('<26I',data('route',104))
def writes():return struct.unpack('<I',data('writes',4))[0]
def route_ack(action,now,display=0,trusted=1):
 p=bytes((0xeb,4,0x74,0x71,0x81,1)) if action==0 else bytes((0xd0,1,0x14 if action==4 else 0x15))
 cpu.mem_write(symbols['packet'],p);return call('RouteReceive',len(p),display,trusted,now)
call('RouteReset');check('route requires attachment and display seed',call('RouteBegin',0)==2 and call('Attach')==0 and call('RouteBegin',0)==2)
cpu.mem_write(symbols['packet'],bytes((0xe0,2,0x1b,17)));check('single notice cannot invent previous display',call('RouteReceive',4,1,1,0)==2)
before=data('route',104);check('untrusted display seed immutable',call('Seed',17,1,0)==8 and data('route',104)==before)
check('route rejects duplicate attachment',call('Attach')==4)
check('route starts with trusted owned pair',call('Seed',17,1,1)==0 and call('RouteBegin',0)==1)
check('route submits exact device info',call('Drive',0,20,0)==0 and data('captured',4)==b'\xeb\x02\xfe\x64' and route_state()[8]==20)
check('display-origin reply cannot grant info',route_ack(0,21,1)==2 and route_state()[0]==1)
cpu.mem_write(symbols['packet'],bytes((0xe0,2,0x1b,213)));check('route refreshes pair during info',call('RouteReceive',4,1,1,21)==0 and route_ack(0,22)==0)
check('route sends refreshed six byte acquisition',call('Drive',23,24,0)==0 and data('captured',6)==bytes((0xd0,4,0xfd,4,213,17)))
cpu.mem_write(symbols['packet'],bytes((0xe0,2,0x1b,3)));check('later display history preserves active frozen packet',call('RouteReceive',4,1,1,25)==0 and route_state()[14:16]==(213,17) and route_state()[21:23]==(3,213))
check('route retries same acquisition',call('Drive',1024,1025,0)==0 and data('captured',6)==bytes((0xd0,4,0xfd,4,213,17)))
check('route grant release reaches completed state',route_ack(4,1026)==0 and call('RouteEnd',1027)==1 and call('Drive',1027,1028,0)==0 and data('captured',4)==b'\xd0\x02\xfd\x05' and route_ack(5,1029)==0 and route_state()[0]==5)
check('next session uses latest owned display history',call('RouteBegin',1030)==1 and route_state()[14:16]==(3,213))
for mode in (1,2):
 call('RouteReset');call('Attach');call('Seed',17,1,1);call('RouteBegin',0)
 check('route transport fault retained '+str(mode),call('Drive',0,1,mode)==7 and route_state()[0]==6 and route_state()[10]==(13 if mode==1 else 55) and call('Drive',2,2,0)==2 and writes()==1)
call('RouteReset');call('Attach');call('Seed',17,1,1);call('RouteBegin',0)
check('route early ack waits for completed write',call('Drive',0,1,3)==0 and route_state()[0]==2 and call('Drive',2,3,3)==0 and route_state()[0]==3)
check('route release early ack completes after write',call('RouteEnd',4)==1 and call('Drive',4,5,3)==0 and route_state()[0]==5)
call('RouteReset');call('Attach');call('Seed',17,1,1);call('RouteBegin',0)
check('route rejects nested drive',call('Drive',0,1,4)==0 and struct.unpack('<I',data('reentrant',4))[0]==4 and writes()==1)
call('RouteReset');call('Attach');call('Seed',17,1,1);call('RouteBegin',0)
check('route blocking write deadline uses completion clock',call('Drive',0,6000,0)==8 and route_state()[0]==6 and route_state()[10]==1460)
call('RouteReset');call('Attach');call('Seed',17,1,1);call('RouteBegin',0)
check('route disconnect during write rejects completion',call('Drive',0,1,5)==8 and call('Drive',2,2,0)==2 and call('Attach')==4)
call('RouteReset');call('Attach');call('Seed',17,1,1);call('RouteBegin',0);call('Drive',0,1,3);call('Drive',2,3,3);call('RouteDisconnect')
check('route grant revoked on disconnect',route_state()[0]==6 and route_state()[13]==1 and route_state()[23]==0 and call('RouteEnd',4)==2)

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':{n:digest(HERE/n) for n in ('runtime/vui-use.c','runtime/vui-use.h','runtime/vui-route.c','runtime/vui-route.h','runtime/protocol.h')},'producerSHA256':digest(Path(__file__)),'originalVoiceSHA256':digest(voice),'scope':'Complete original VUI worker 337b4 for 32 info/start/end acknowledgment combinations, original D0:14/15, EB:74 and E0:1B receiver branches and production ARM workflow/route fault checks. OS transport/waits/events/log/foreground, synchronous route transport and speech body are fixtures. No actual MCU, SDK recognition, display or microphone authority.', 'controllerIntegrated':False,'physicalHardwareTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/vui-use-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
