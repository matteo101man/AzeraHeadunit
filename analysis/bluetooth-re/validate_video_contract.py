"""Execute original LibVideo ARM lifecycle and camera-switch branches.
Native thread, video device, backup, codec, event and window APIs are fixtures.
"""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
original=ROOT/'My Device/DiskA/application/AV/LibVideo.dll';pe=pefile.PE(str(original));base=pe.OPTIONAL_HEADER.ImageBase
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(base,(pe.OPTIONAL_HEADER.SizeOfImage+4095)&~4095);cpu.mem_write(base,pe.get_memory_mapped_image());cpu.mem_map(0x700000,0x30000)
ordinals=json.loads((HERE/'ordinal-maps.json').read_text());stubs={}
for d in pe.DIRECTORY_ENTRY_IMPORT:
 for imp in d.imports:
  address=0x720000+len(stubs)*16;name=imp.name.decode() if imp.name else ordinals.get(d.dll.decode().lower(),{}).get(str(imp.ordinal),str(imp.ordinal))
  stubs[address]=name;cpu.mem_write(imp.address,struct.pack('<I',address))
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3);events=[];thread_result=77;backup_result=0xffffffff;camera_state=0;camera_read_ok=1
# These algorithmic helpers are distinct fixture boundaries, not decompiled or
# driver-validation evidence. Original caller branches and mutations still run.
internal={0x1014d4:'RestoreBackup',0x1027c4:'SetVideoSize',0x1049bc:'SetBright'}
def record(uc,address):
 name=stubs.get(address,internal.get(address))
 if name is None:return
 args=[uc.reg_read(r) for r in regs];sp=uc.reg_read(UC_ARM_REG_SP)
 events.append({'name':name,'args':args,'stack':[struct.unpack('<I',uc.mem_read(sp+i*4,4))[0] for i in range(3)]})
 result=thread_result if name=='CreateThread' else backup_result if name=='lBackupGetBackupData' else 1
 if name=='DeviceIoControl' and args[1]==0x1010438:
  output=word(sp);length=word(sp+4)
  assert length==1 and output
  # A failing driver may modify an output buffer; its bytes are not confirmed.
  uc.mem_write(output,bytes([camera_state]));result=camera_read_ok
 uc.reg_write(UC_ARM_REG_R0,result);uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
def hook(uc,address,size,unused):record(uc,address)
cpu.hook_add(UC_HOOK_CODE,hook,begin=0x720000,end=0x72ffff)
for address in internal:cpu.hook_add(UC_HOOK_CODE,hook,begin=address,end=address)
def word(address):return struct.unpack('<I',cpu.mem_read(address,4))[0]
def put(offset,value):cpu.mem_write(0x700000+offset,struct.pack('<I',value&0xffffffff))
def get(offset):return word(0x700000+offset)
def call(address,*args):
 for r,a in zip(regs,args):cpu.reg_write(r,a&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x72fff0)
 cpu.emu_start(address,0x72fff0,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x72fff0,'Incomplete original call '+hex(address)
 return cpu.reg_read(UC_ARM_REG_R0)
def reset():
 cpu.mem_write(0x700000,bytes(512));put(0x2c,0x700800);put(0x38,88);put(0x48,11);put(0x4c,13);put(0x50,14);put(0x6c,99);put(0xc8,3)
 cpu.mem_write(0x10a2b4,struct.pack('<I',12));events.clear()
def named(name):return [e for e in events if e['name']==name]
def lifecycle():return [e['name'] for e in events if e['name'] in ('EventModify','SetThreadPriority','SendMessageW','PostMessageW','TerminateThread','CloseHandle')]
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
for thread_result in (0,77):
 for backup_result in (0xffffffff,0):
  reset();result=call(0x1048d0,0x700000,88)
  check('Init returns one regardless worker creation '+str((thread_result,backup_result)),result==1 and get(0x40)==thread_result and get(0x54)==1 and get(0x58)==1 and get(0x5c)==0)
  created=named('CreateThread')[0]
  check('Init thread entry context and output ABI '+str((thread_result,backup_result)),created['args']==[0,0,0x104278,0x700000] and created['stack'][:2]==[0,0x700044])
  check('Init applies priority even for zero thread '+str((thread_result,backup_result)),named('SetThreadPriority')[0]['args'][:2]==[thread_result,3])
  check('Init backup branch '+str((thread_result,backup_result)),bool(named('lBackupSetBackupData'))==(backup_result==0xffffffff) and bool(named('RestoreBackup'))==(backup_result==0))
  check('Init video size and codec boundaries '+str((thread_result,backup_result)),named('SetVideoSize')[0]['args'][:2]==[0x700000,3] and named('lmmCodecSetVideoSize')[0]['args'][0]==3)
  events.clear();call(0x1048d0,0x700000,89)
  check('Init retry depends on retained thread handle '+str((thread_result,backup_result)),len(named('CreateThread'))==(1 if thread_result==0 else 0) and get(0x38)==89)
for thread in (0,77):
 reset();put(0x40,thread);check('Begin returns one without proving renderer '+str(thread),call(0x1015dc,0x700000)==1)
 check('Begin mutation/event gated on worker '+str(thread),get(0x64)==(1 if thread else 0) and get(0x68)==(1 if thread else 0) and get(0x70)==(99 if thread else 0) and len(named('EventModify'))==(1 if thread else 0))
 put(0x58,1);put(0x88,1);events.clear();call(0x101684,0x700000)
 check('Close leaves worker and run flag live '+str(thread),get(0x40)==thread and get(0x58)==1 and get(0x88)==0 and not named('TerminateThread') and not named('CloseHandle') and not named('WaitForSingleObject'))
 if thread:check('Close event reset then output signal',[e['args'][:2] for e in named('EventModify')]==[[11,2],[12,3]] and get(0x64)==0)
for authority in (0,0x12,0x15,0x16,0x70):
 reset();put(0x40,77);put(0xc,2);put(8,authority)
 check('Show camera updates stored status '+hex(authority),call(0x101a74,0x700000,1)==1 and get(0x18)==1 and get(0x1c)==0 and get(0x64)==1)
 check('Show camera raises worker priority '+hex(authority),named('SetThreadPriority')[0]['args'][:2]==[77,2])
 check('Special authority synchronous window event '+hex(authority),len(named('SendMessageW'))==(1 if authority==0x16 else 0))
 if authority==0x16:check('Special camera window message ABI',named('SendMessageW')[0]['args']==[88,0xb002,0x25,7])
 events.clear();call(0x101a74,0x700000,1)
 check('Repeated camera show avoids duplicate restart '+hex(authority),not lifecycle())
 events.clear();put(0xe0,2);call(0x101a74,0x700000,0)
 check('Camera exit restarts only recovered authorities '+hex(authority),get(0x18)==0 and get(0x64)==(1 if authority not in (0,0x12,0x15,0x16) else 0))
 check('Camera exit AUX post condition '+hex(authority),len(named('PostMessageW'))==(1 if authority==0x12 else 0))
 if authority==0x12:check('Camera exit window notification ABI',named('PostMessageW')[0]['args']==[88,0xb002,0x12,2])
reset();put(0x40,77);put(0xc,0)
check('PGS path changes separate stored field',call(0x101a74,0x700000,1)==0 and get(0x1c)==1 and get(0x18)==0 and get(0x64)==1)
check('Zero show return is not proof of failed start',bool(named('EventModify')))
for value in (0,2,255):
 reset();put(0x18,1);put(0x1c,1);call(0x101778,0x700000,value)
 check('SetRearviewStatus writes configuration only '+str(value),get(0xc)==value and get(0x18)==1 and get(0x1c)==1 and not lifecycle())
for illum in (0,1,2,0xffffffff):
 for flag in (0,1):
  for setup in (0,1):
   reset();put(0x30,setup);put(0xb4,7);result=call(0x104d3c,0x700000,illum,flag)
   check('Illuminate normalization '+str((illum,flag,setup)),result==(1 if illum else 0) and get(0xdc)==(1 if illum else 0))
   check('Illuminate brightness flag '+str((illum,flag,setup)),len(named('SetBright'))==(0 if flag else 1))
   if not flag:check('Illuminate brightness sign '+str((illum,setup)),named('SetBright')[0]['args']==[0x700000,1,(-7 if setup else 7)&0xffffffff,1])
reset();put(0x40,77);put(0x58,1);call(0x104830,0x700000)
check('Destructor stops flag then force-terminates worker',get(0x58)==0 and named('TerminateThread')[0]['args'][:2]==[77,0] and not named('WaitForSingleObject'))
check('Destructor closes event handles but not thread token',[e['args'][0] for e in named('CloseHandle')]==[12,11,13,14])
for camera_state in range(256):
 reset();put(0x64,1);put(0xe4,1);put(0x70,0);put(0x6c,1);camera_read_ok=1
 present=bool(camera_state&1) and camera_state!=0x4b
 result=call(0x101d64,0x700000,23)
 check('Original camera signal byte '+str(camera_state),result==int(present) and bool(named('CloseHandle'))==(not present))
 query=named('DeviceIoControl')[0]
 assert query['args']==[23,0x1010438,0,0] and query['stack'][1]==1
reset();put(0x64,1);put(0xe4,1);put(0x70,0);put(0x6c,1);camera_state=1;camera_read_ok=0
check('Failed camera query can still report signal',call(0x101d64,0x700000,23)==1 and not named('CloseHandle'))
reset();put(0x64,1);put(0xe4,2);put(0x70,0);put(0x6c,1)
check('Unexpected decoder-init result skips signal query',call(0x101d64,0x700000,23)==0 and not named('DeviceIoControl'))
report={'passed':True,'caseCount':len(cases),'cases':cases,'originalSHA256':hashlib.sha256(original.read_bytes()).hexdigest(),
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Original ARM init, begin/close, camera/PGS switch, status write, illumination caller, destructor and camera signal-query branches; all thread/event/window/video/backup/codec/GDI boundaries simulated.',
 'nativeLibraryInitialized':False,'cameraPresented':False,'physicalReadiness':False}
(HERE/'video-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'caseCount':len(cases),'physicalReadiness':False}))
