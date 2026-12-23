"""Compile unchanged standalone collector ARM; fixture CE boundaries, execute phone UI/workers."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'; BUILD=HERE/'build/phone-ui-tests'; BUILD.mkdir(parents=True,exist_ok=True)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
files=set()
def tree(p):
 p=p.resolve()
 if p in files:return ''
 files.add(p);s=p.read_text()
 return s+'\n'+'\n'.join(tree(p.parent/q) for q in re.findall(r'^#include "([^"]+)"',s,re.M))
source=tree(HERE/'collector.c'); pins={str(p.relative_to(HERE)).replace('\\','/'):sha(p) for p in sorted(files)}
names=list(dict.fromkeys(re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(',source)))
names=list(dict.fromkeys(names+['CreateThread','GetExitCodeThread','FindWindowW']))
asm=['.syntax unified','.arm','.section .text.api,"ax",%progbits']
for name in names:asm += [f'.global {name}',f'.type {name},%function',f'{name}:','bx lr']
(BUILD/'imports.s').write_text('\n'.join(asm)+'\n')
(BUILD/'layout.ld').write_text('ENTRY(CollectorEntry)\nSECTIONS { . = 0x11000; .text : { *(.text*) *(.rodata*) } . = ALIGN(4096); .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) } }\n')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'; common=[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm']
def run(cmd):
 r=subprocess.run(cmd,cwd=BUILD,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
run(common+['-O0','-ffreestanding','-fshort-wchar','-fno-builtin','-fno-pic','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-c',str(HERE/'collector.c'),'-o','collector.o'])
run(common+['-c','imports.s','-o','imports.o'])
run([str(zig),'build-exe','collector.o','imports.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T','layout.ld','-femit-bin=collector.elf','-fentry=CollectorEntry'])
with (BUILD/'collector.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()};sections=[(s['sh_addr'],s.data()) for s in e.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS']
class UI:
 def __init__(self,available=False,fault=None):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x6f0000);self.u.mem_map(0x700000,0x200000)   # app image + statics up to 0x700000 (cloud features grew .bss past 0x510000)
  for addr,data in sections:self.u.mem_write(addr,data)
  self.available=available;self.fault=fault;self.clock=10000;self.jobs={};self.next_handle=100;self.packets=[];self.labels=[];self.icons=[];self.closed=[];self.state={0:1,1:1,2:255,5:1,6:1,7:0,8:1,10:0x1234,19:0,20:1,21:0}
  self.gdi_next=1000;self.gdi_ptr=0x7b0000;self.gdi_selected={};self.gdi_bitmaps={};self.gdi_headers=[];self.gdi_deleted=[]
  self.hooks={symbols[n]:n for n in names}
  for n in ('label','shape','icon_poly','logline','bluetooth_menu_background'):self.hooks[symbols[n]]=n
  self.u.hook_add(UC_HOOK_CODE,self.hook)
 def words(self,p,n):return struct.unpack('<'+'I'*n,self.u.mem_read(p,n*4))
 def put(self,p,v):self.u.mem_write(p,struct.pack('<I',v&0xffffffff))
 def word(self,n):return self.words(symbols[n],1)[0]
 def set(self,n,v):self.put(symbols[n],v)
 def wide(self,p):
  if not p:return ''
  b=bytearray()
  while len(b)<8192:
   c=bytes(self.u.mem_read(p+len(b),2))
   if c==b'\0\0':break
   b.extend(c)
  return b.decode('utf-16le')
 def status_details(self):return [self.wide(symbols['gm_status_badges']+i*492) for i in range(self.word('gm_status_present'))]
 def ret(self,v):self.u.reg_write(UC_ARM_REG_R0,v&0xffffffff);self.u.reg_write(UC_ARM_REG_PC,self.u.reg_read(UC_ARM_REG_LR))
 def hook(self,u,pc,size,data):
  if pc not in self.hooks:return
  name=self.hooks[pc];a=[u.reg_read(r) for r in REGS];sp=u.reg_read(UC_ARM_REG_SP);r=0
  if name=='GetTickCount':r=self.clock
  elif name=='SetDIBitsToDevice':self.icons.append((a[1],a[2],a[3],self.words(sp,1)[0]));r=self.words(sp,5)[4]
  elif name=='CreateCompatibleDC':self.gdi_next+=1;r=self.gdi_next
  elif name=='CreateCompatibleBitmap':self.gdi_next+=1;r=self.gdi_next  # navigation bar cache (pages.c)
  elif name in ('CreatePen','CreateSolidBrush'):self.gdi_next+=1;r=self.gdi_next
  elif name in ('BitBlt','Polyline','Polygon'):r=1
  elif name=='GetWindowThreadProcessId':r=0  # window/process query used by later UI pages; not part of these checks
  elif name in ('CreateFileMappingW','MapViewOfFile','GetModuleFileNameW','CreateProcessW'):r=0  # helper processes (music, video) unavailable in this harness
  elif name=='FindFirstFileW':r=0xffffffff  # update-inbox check (ui/boot-health.c); no inbox in this harness
  elif name=='SetViewportOrgEx':r=1  # GDI/window call added by the UI overhaul; no observable state for these checks
  elif name=='CreateDIBSection':
   header=self.words(a[1],10);width,height=header[1:3];assert header[0]==40 and header[3]==0x200001
   self.gdi_next+=1;r=self.gdi_next;self.put(a[3],self.gdi_ptr);self.gdi_bitmaps[r]=(self.gdi_ptr,width,height);self.gdi_ptr+=width*height*4;self.gdi_headers.append(header)
  elif name=='SelectObject':r=self.gdi_selected.get(a[0],1);self.gdi_selected[a[0]]=a[1]
  elif name=='AlphaBlend':
   tail=self.words(sp,7);assert tail[6]==0x01ff0000 and self.gdi_selected[tail[1]] in self.gdi_bitmaps
   self.icons.append((a[1],a[2],a[3],tail[0]));r=1
  elif name in ('DeleteObject','DeleteDC'):self.gdi_deleted.append(a[0]);r=1
  elif name=='GetLastError':r=6
  elif name=='GetModuleHandleW':r=0 if self.fault=='core' else 1
  elif name=='GetProcAddressW':
   n=self.wide(a[1]);r=0 if self.fault=='export' else symbols.get(n,0)
  elif name=='CreateThread':
   if self.fault!='create':self.next_handle+=1;r=self.next_handle;self.jobs[r]=dict(fn=a[2],arg=a[3],result=259)
  elif name=='GetExitCodeThread':
   self.put(a[1],self.jobs[a[0]]['result']);r=int(self.fault!='exit')
  elif name=='WaitForSingleObject':assert a[1]==0;r=258 if self.fault=='wait' else 0
  elif name=='CloseHandle':
   r=int(self.fault!='close')
   if r:self.closed.append(a[0])
  elif name=='FindWindowW':assert self.wide(a[0])=='AzeraBtOwnerBridge1' and self.wide(a[1])=='AzeraBtOwnerBridge1';r=0x444 if self.available else 0
  elif name=='SendMessageTimeout':
   flags,timeout,out=self.words(sp,3);assert(flags,timeout)==(0,250)
   tag,n,p=self.words(a[3],3);q=self.words(p,6);assert q[:3]==(0x41425431,1,n);self.packets.append(q)
   op,arg=q[4:];value=0x40000001 if op==0 else (0x40000000|self.state.get(arg,0)) if op==6 else 1
   self.put(out,value);r=int(self.fault!='timeout')
  elif name=='label':
   tail=self.words(sp,5);self.labels.append((self.wide(a[1]),a[2],a[3],tail[0],tail[1]));r=0
  elif name=='RegOpenKeyExW':r=2   # 2.0.17 Settings 'Radio view' tile: no saved value (globe)
  elif name=='LoadLibraryW':r=0   # 2.0.20 GPS reader (ui/gps-feed.c): no toolhelp.dll here, so 'GPS: no process list'
  elif name=='GetFileAttributesW':r=0xffffffff   # 2.0.20 GPS log: no stick, no file
  elif name in ('shape','icon_poly','logline','bluetooth_menu_background'):pass
  else:raise AssertionError('Unexpected CE boundary '+name)
  self.ret(r)
 def call(self,fn,*args):
  fn=symbols[fn] if isinstance(fn,str) else fn
  for reg,v in zip(REGS,list(args)+[0]*4):self.u.reg_write(reg,v)
  sp=0x8ff000;self.u.reg_write(UC_ARM_REG_SP,sp);self.u.reg_write(UC_ARM_REG_LR,0x700000)
  if len(args)>4:self.u.mem_write(sp,struct.pack('<'+'I'*(len(args)-4),*args[4:]))
  self.u.emu_start(fn,0x700000,count=getattr(self,'instruction_budget',4000000))
  assert self.u.reg_read(UC_ARM_REG_PC)==0x700000,'ARM instruction budget exhausted'
  return self.u.reg_read(UC_ARM_REG_R0)
 def touch(self,x,y):return self.call('gm_page_tap',x,y)
 def paint(self):self.labels=[];self.call('gm_draw_page',1);return '\n'.join(t[0] for t in self.labels)
 def finish(self,h=None):
  h=h or self.word('bt_owner_thread');self.jobs[h]['result']=self.call(self.jobs[h]['fn'],0)
  self.call('bluetooth_owner_poll')
 def connected(self):
  self.call('bluetooth_owner_start',0);self.finish();self.finish()
  assert self.word('bt_owner_available') and self.word('bt_route_state_ready')
cases=[]
def check(label,fn):fn();cases.append(label)
def routes():
 for point,page in [((200,108),3),((585,108),2)]:   # 1.9.9: Contacts, Calls (pairing lives on the Bluetooth page)
  x=UI();x.set('gm_page',2);x.touch(*point);assert x.word('bt_menu_open') and x.word('bt_menu_page')==page
  text=x.paint();assert 'Phone' in text and len(x.icons)>=5
  for _,xx,yy,w,h in x.labels:assert xx>=0 and yy>=0 and xx+w<=800 and yy+h<=480
  x.touch(102,438);assert x.word('gm_page')==0 and not x.word('bt_menu_open')
 # Sources > Bluetooth (3x3 grid tile 4: row 1, col 1) opens the car-source page for Bluetooth audio (mode 0x20).
 x=UI();x.set('gm_page',1);x.touch(400,224);assert x.word('gm_page')==2 and x.word('bt_menu_open') and x.word('bt_menu_page')==1 and x.word('gm_bt_return')==1 and x.word('gm_cs_mode')==0x20   # devices page; car still asked for Bluetooth audio
 x.touch(670,44);assert x.word('gm_page')==1 and not x.word('bt_menu_open')   # close returns to Sources
check('The Contacts and Calls Phone hub tiles route the full menu, Sources Bluetooth opens the Bluetooth devices page (and asks for Bluetooth audio), closing returns to Sources; footer remains usable and label bounds fit',routes)
def draft():
 # Manual dialing removed (2026-11-15): the Calls page has no keypad; numbers come from Contacts.
 x=UI();x.set('gm_page',2);x.touch(585,108);x.finish();assert not x.word('bt_owner_thread')
 for point in [(165,244),(247,244),(329,244),(165,358),(455,358),(595,358)]:x.touch(*point)  # former keypad/Delete/+ spots (centred)
 assert x.wide(symbols['bt_dial_display'])=='' and not x.packets
 text=x.paint();assert 'Choose a contact to call' in text and not any(l[0] in ('1','2','3','Delete','+') for l in x.labels)
 x.touch(324,244);assert not x.packets and not x.word('bt_owner_thread')
 assert 'not initialized' in x.wide(x.word('bt_request_status'))
check('Calls page has no manual keypad; explicit Call remains blocked without IPC',draft)
def mutations():
 for state in (255,4,0,1):
  x=UI(True);x.connected();x.set('bt_call_ready',1);x.set('bt_call_state',state);x.set('bt_call_at',x.clock);x.set('bt_owner_snapshot_ready',1);x.set('bt_owner_snapshot_at',x.clock)
  x.set('bt_owner_available',0)   # no bridge endpoint (factory btNeoP): no control
  assert x.call('gm_ui_bt_control_ready')==0
  before=len(x.packets)
  for op in range(1,16):
   if op==6:continue
   x.call('bluetooth_owner_start',op);assert not x.word('bt_owner_thread') and x.word('bt_owner_result')==3
  for fn,args in [('bluetooth_owner_play',(0,)),('bluetooth_owner_play',(1,)),('bluetooth_owner_transport',(0,)),('bluetooth_owner_transport',(1,)),('bluetooth_owner_manage',(8,0)),('bluetooth_owner_call',(10,0)),('bluetooth_owner_call',(11,0)),('bluetooth_owner_call',(12,ord('2'))),('bluetooth_owner_call',(13,0)),('bluetooth_owner_call',(14,0)),('bluetooth_select_source',())]:x.call(fn,*args)
  assert len(x.packets)==before and x.call('bluetooth_standalone_idle')==0
  if state==1:assert 'switching unsupported' in x.wide(x.call('bluetooth_call_text'))
check('Without the bridge endpoint (factory btNeoP), connected idle/incoming/active/held state never enables any AB mutation or legacy source request',mutations)
def bridge_grants():
 # install/bt-bridge.h: AzeraBtOwnerBridge1 exists only in the bridge btNeoP, so an answered PING is the managed backend
 x=UI(True);x.connected();assert x.call('gm_ui_bt_control_ready')==1
 before=len(x.packets);x.call('bluetooth_owner_start',8)   # the gate gm_ui_bt_control_ready() guards (car-link/reverse/voice idle checks sit above it)
 assert x.word('bt_owner_thread'),x.word('bt_owner_result')
 x.finish()
 assert any(pk[4]==8 for pk in x.packets[before:]),x.packets[before:]
check('Bridge endpoint (answered PING) enables control: DISCOVERABLE (op 8) is sent to the bridge',bridge_grants)
def touched_controls():
 for state in (255,4,0):
  x=UI(True);x.connected();x.set('bt_owner_available',0);x.set('gm_page',2);x.set('bt_menu_open',1);x.set('bt_menu_page',2)
  x.set('bt_call_ready',1);x.set('bt_call_state',state);x.set('bt_call_at',x.clock)
  before=len(x.packets)
  # Bluetooth dialog is centred: screen x = layout x - 105 (GM_BT_SHIFT)
  for point in [(324,244),(474,244),(324,282),(324,320),(474,320),(247,244)]:x.touch(*point)  # call buttons centred after keypad removal
  assert len(x.packets)==before and not x.word('bt_owner_thread')
  x.paint()
  x.set('bt_menu_page',0)
  for point in [(195,325),(385,325),(585,325),(205,285),(395,285),(605,285)]:x.touch(*point)
  assert len(x.packets)==before and not x.word('bt_owner_thread')
check('Actual call/music touch paths remain mutation-free without the bridge endpoint (idle/incoming/active)',touched_controls)
def readonly_faults():
 for field,value in [(8,6),(7,1),(7,6)]:
  x=UI(True);x.state[field]=value;x.call('bluetooth_owner_start',1003);x.finish()
  assert not x.word('bt_route_state_ready') and x.word('bt_owner_result')==3
 x=UI(True,'timeout');x.call('bluetooth_owner_start',0);x.finish()
 assert not x.word('bt_owner_available') and all(p[4]==0 for p in x.packets)
 x=UI(True);x.state[7]=255;x.state[8]=0;x.call('bluetooth_owner_start',1003);x.finish()
 assert x.word('bt_route_state_ready') and not x.call('bluetooth_standalone_connected')
check('Actual read-only worker rejects invalid count/slot and timeout; empty selected sentinel never implies connected service',readonly_faults)
def freshness():
 x=UI(True);x.connected();assert x.call('bluetooth_standalone_available')==1 and x.call('bluetooth_standalone_connected')==1
 x.clock+=3000;assert x.call('bluetooth_standalone_available')==1
 x.clock+=1;assert x.call('bluetooth_standalone_available')==0
 x.set('bt_route_state_at',x.clock);x.set('bt_route_module',0);assert not x.call('bluetooth_standalone_available')
 x.set('bt_route_module',1);x.set('bt_route_connection',0);assert not x.call('bluetooth_standalone_connected')
 x.set('bt_route_connection',1);x.set('bt_route_s3',0);x.set('bt_route_s5',0);assert not x.call('bluetooth_standalone_connected')
check('Real standalone read guards require fresh module/connection/service fields; 3000ms inclusive boundary',freshness)
def resolver():
 for fault in ('core','export','create'):
  x=UI(True,fault);x.call('bluetooth_owner_start',0);assert not x.word('bt_owner_thread') and not x.word('bt_owner_available') and not x.packets
check('Missing CE core/thread exports and failed CreateThread remain unavailable with no synchronous fallback',resolver)
def join():
 for kind in ('owner','saved'):
  for fault in ('exit','wait','close'):
   x=UI();h=123;x.jobs[h]=dict(fn=0,result=259);x.set('bt_'+kind+'_thread',h);x.set('bt_owner_exit' if kind=='owner' else 'bt_saved_exitcode',symbols['GetExitCodeThread'])
   x.call('bluetooth_workers_shutdown');assert not x.call('bluetooth_workers_drained')
   x.call('bluetooth_menu_poll');assert x.word('bt_'+kind+'_thread')==h
   x.jobs[h]['result']=3;x.fault=fault;x.call('bluetooth_menu_poll');assert x.word('bt_'+kind+'_thread')==h and not x.call('bluetooth_workers_drained')
   if fault=='close':assert x.word('bt_'+kind+'_close_error')==6
   n=len(x.jobs);x.call('bluetooth_owner_start',0);x.call('bluetooth_saved_refresh');assert len(x.jobs)==n
   x.fault=None;x.call('bluetooth_menu_poll');assert not x.word('bt_'+kind+'_thread') and x.call('bluetooth_workers_drained') and h in x.closed
check('Both actual worker polls retain pending/error handles; shutdown blocks starts; terminal wait+successful close required for drain',join)
assert all(sha(HERE/p)==v for p,v in pins.items())
report=dict(passed=True,compiledARM=True,checks=len(cases),cases=cases,producerSHA256=sha(Path(__file__)),source_sha256=pins,fixtureELFSHA256=sha(BUILD/'collector.elf'),productionArtifactsChanged=False,nativeDriverTested=False,physicalHardwareTested=False,managedBluetoothControlReady=False,limitations=['Unchanged production translation unit compiled separately at O0. CE IPC, thread completion, drawing and clock are controlled boundary fixtures.','No actual Bluetooth backend, pairing, call audio or phonebook synchronisation is proved. Native endpoint and shutdown coverage is a separate report.'])
(OUT/'phone-ui-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');(BUILD/'phone-ui-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
