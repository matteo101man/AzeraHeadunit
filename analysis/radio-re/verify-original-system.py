"""Original LibSystem ARM source/mode transitions; imported subsystems are fixtures.
Analysis only: no native library, transport, driver or readiness activation.
"""
from pathlib import Path
import hashlib,json,struct,sys
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
path=ROOT/'My Device/DiskA/application/AV/LibSystem.dll';pe=pefile.PE(str(path));base=pe.OPTIONAL_HEADER.ImageBase
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(base,(pe.OPTIONAL_HEADER.SizeOfImage+4095)&~4095);cpu.mem_write(base,pe.get_memory_mapped_image());cpu.mem_map(0x700000,0x30000)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3);STATE=0x700000;DATA=0x70e000;used_imports=set()
ordinals=json.loads((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_text());stubs={};events=[];cases=[];traces=[];visited=set()
entries={0x10302c,0x102f5c,0x102b4c,0x102374,0x10224c,0x102800,0x102d08,0x102d90}
for descriptor in pe.DIRECTORY_ENTRY_IMPORT:
 for imp in descriptor.imports:
  address=0x720000+len(stubs)*16
  stubs[address]=imp.name.decode() if imp.name else ordinals.get(descriptor.dll.decode().lower(),{}).get(str(imp.ordinal),str(imp.ordinal))
  cpu.mem_write(imp.address,struct.pack('<I',address))
def put(offset,value):cpu.mem_write(STATE+offset,struct.pack('<I',value&0xffffffff))
def word(offset):return struct.unpack('<I',cpu.mem_read(STATE+offset,4))[0]
def hook(machine,address,size,unused):
 if address in entries:visited.add(address)
 name=stubs.get(address)
 if name is None:return
 used_imports.add(name)
 args=[machine.reg_read(r) for r in regs];result=1
 if name=='lSoundGetSoundAuthority':result=authority
 elif name=='lCommSendData':
  packet=bytes([args[0]&255,args[2]+1,args[1]&255])+bytes(machine.mem_read(args[3],args[2]))
  events.append({'name':name,'packet':packet.hex(),'args':args[:3]});result=send_result
 else:
  if name!='lCommRetailMsg':events.append({'name':name,'args':args,'restartAtCall':word(0x58),'selectedSourceAtCall':word(8),'powerAtCall':word(0xa0)})
  if name.endswith('ModeStart'):result=start_result
  elif name in ('__security_check_cookie','__GSHandlerCheck'):result=0
 machine.reg_write(UC_ARM_REG_R0,result&0xffffffff);machine.reg_write(UC_ARM_REG_PC,machine.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
def reset(source=0x81,restart=0,old_authority=1,start=1,send=1,power=0):
 global authority,start_result,send_result
 authority=old_authority;start_result=start;send_result=send
 cpu.mem_write(STATE,bytes(0x10000));put(8,source);put(0x58,restart);put(0xa0,power);events.clear()
def call(address,*args):
 for reg,value in zip(regs,args):cpu.reg_write(reg,value&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ef00);cpu.reg_write(UC_ARM_REG_LR,0x72fff0);cpu.emu_start(address,0x72fff0,count=500000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x72fff0,'Incomplete original call '+hex(cpu.reg_read(UC_ARM_REG_PC))
 return cpu.reg_read(UC_ARM_REG_R0)
def source_on(value):cpu.mem_write(DATA,bytes([value])+bytes(3));return call(0x10302c,STATE,1,DATA)
def check(name,ok):
 assert ok,name+' events='+str(events)
 cases.append(name)
def modes():return [(e['name'],e['args'][0]) for e in events if e['name'].endswith(('ModeStart','ModeEnd'))]
def packets():return [e['packet'] for e in events if e['name']=='lCommSendData']
def trace(name,result):traces.append({'case':name,'returnU32':result,'state':{'selectedSource':word(8),'accState':word(0xc),'restart':word(0x58),'previousPower':word(0x9c),'power':word(0xa0)},'events':events[:]})
for source in (0x71,0x81,0x82):
 for result in (1,7,0,0xffffffff):
  reset(source=0xa5,start=result);returned=source_on(source);ok=result in (1,7)
  check(f'different source {source:02x} start {result:x} return/state',returned==result and word(8)==(source if ok else 0xa5) and word(0xa0)==1)
  check(f'different source {source:02x} start {result:x} ACK/order',packets()==([f'e00204{source:02x}'] if ok else []) and modes()==[('lRadioModeEnd',1),('lRadioModeStart',source)])
  if ok:check(f'different source {source:02x} ACK after ModeStart',[e['name'] for e in events].index('lRadioModeStart')<[e['name'] for e in events].index('lCommSendData'))
  trace(f'different-{source:02x}-{result:x}',returned)
for restart in (0,1):
 for result in (1,0,0xffffffff):
  reset(source=0x81,restart=restart,start=result);returned=source_on(0x81)
  expected=2 if restart and result==1 else 1
  check(f'same source restart={restart} start={result:x} ACK count',packets()==['e0020481']*expected)
  check(f'same source restart={restart} start={result:x} transition',modes()==([('lRadioModeEnd',1),('lRadioModeStart',0x81)] if restart else []) and word(0x58)==0 and returned==(result if restart else 0xffffffff))
  if restart:check(f'restart flag cleared before ModeStart result={result:x}',next(e for e in events if e['name']=='lRadioModeStart')['restartAtCall']==0)
  trace(f'same-{restart}-{result:x}',returned)
for send in (0,0xffffffff,1):
 reset(source=0xa5,send=send);returned=source_on(0x81)
 check(f'send result {send:x} ignored',returned==1 and word(8)==0x81 and packets()==['e0020481'])
for source in (0x70,0xca,0,0xff):
 reset();returned=source_on(source)
 check(f'invalid source {source:02x} does not dispatch/change power/ACK',returned==0xffffffff and not modes() and not packets() and word(8)==0x81 and word(0xa0)==0 and word(0xc)==2)
for current,restart,expected in [(0x81,0,0x20),(0xc9,0,0xffffffff),(0xc9,1,0x20)]:
 reset(source=current,restart=restart);returned=source_on(0xc9)
 setters=[e['args'][0] for e in events if e['name']=='lSoundSetSoundAuthority']
 check(f'C9 special current={current:x} restart={restart}',returned==expected and not packets() and setters==([0x20] if current!=0xc9 or restart else []) and word(8)==0xc9)
 trace(f'C9-{current:x}-{restart}',returned)
for old,name in [(1,'lRadioModeEnd'),(5,'lIPODModeEnd'),(6,'lXMModeEnd'),(9,'lCDPModeEnd'),(0x12,'lAuxModeEnd'),(0x14,'lUSBModeEnd'),(0x21,'lTMUModeEnd')]:
 for new,handoff in [(0,0),(1,1)]:
  reset(old_authority=old);returned=call(0x102b4c,STATE,new,0x81)
  check(f'coordinator old={old:x} new={new} handoff ordering',modes()==[(name,handoff)]+([('lRadioModeStart',0x81)] if new else []))
for mode,name,argument in [(1,'lRadioModeStart',0x82),(5,'lIPODModeStart',0xffffffff),(6,'lXMModeStart',0x90),(9,'lCDPModeStart',0xffffffff),(0x12,'lAuxModeStart',0xffffffff),(0x14,'lUSBModeStart',0xffffffff),(0x21,'lTMUModeStart',0xffffffff)]:
 reset(start=7);returned=call(0x10224c,STATE,mode,argument)
 check(f'actual mode start dispatcher {mode:x}',returned==7 and len(modes())==1 and modes()[0][0]==name)
for power in range(5):
 reset(power=power);call(0x102800,STATE,power);check(f'unchanged power {power} leaves previous unchanged',word(0xa0)==power and word(0x9c)==0)
 reset(power=power);call(0x102800,STATE,(power+1)%5);check(f'power transition {power} stores previous',word(0x9c)==power and word(0xa0)==(power+1)%5)
reset(power=2);call(0x102800,STATE,5);check('invalid power does not mutate',word(0xa0)==2 and word(0x9c)==0)
reset();returned=call(0x102d08,STATE)
check('ACC off ends old mode with zero before E0:01',returned==100 and word(0xc)==1 and modes()==[('lRadioModeEnd',0)] and packets()==['e0020170'] and [e['name'] for e in events].index('lRadioModeEnd')<[e['name'] for e in events].index('lCommSendData'));trace('ACC-off',returned)
for payload,expected_power,expected_return in [(b'\x00\x00',2,0x66),(b'\x00\x01',4,0x67),(b'\x01\x00',3,0x68)]:
 reset(source=0x81);cpu.mem_write(DATA,payload);returned=call(0x102d90,STATE,2,DATA)
 check(f'power off {payload.hex()} ends before E0:05',returned==expected_return and word(0xa0)==expected_power and word(8)==0 and modes()==[('lRadioModeEnd',0)] and packets()==['e0020570'] and [e['name'] for e in events].index('lRadioModeEnd')<[e['name'] for e in events].index('lCommSendData'));trace('power-off-'+payload.hex(),returned)
check('all required original coordinator entries executed',entries<=visited)
report={'passed':True,'caseCount':len(cases),'cases':cases,'traces':traces,'originalSHA256':hashlib.sha256(path.read_bytes()).hexdigest(),'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'sourceFilesSHA256':{str(path.relative_to(ROOT)):hashlib.sha256(path.read_bytes()).hexdigest(),'analysis/bluetooth-re/ordinal-maps.json':hashlib.sha256((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_bytes()).hexdigest()},'originalExecutedEntries':[f'{a:08X}' for a in sorted(visited)],'importFixtures':sorted(used_imports),'scope':'Actual original LibSystem ARM coordinator/source/power transitions executed. Only imports are stubbed; ModeStart/End, SoundAuthority getter/setter, comm sending, logging, backup and GPS/TMU services are explicit external fixtures. Trace packets are application serialization, not UART/driver delivery. No native transport, actual audio routing, physical tuner acceptance or readiness claim.','nativeRun':False,'physicalHardwareTested':False}
(HERE/'original-system-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases),'originalSHA256':report['originalSHA256']}))
