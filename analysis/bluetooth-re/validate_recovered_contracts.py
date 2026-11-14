"""Execute original ARM playback and service-state paths; all states are fixtures."""
from pathlib import Path
import sys,json,struct,hashlib
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/prototypes/bt-route-proof'))
from execute_request_route import Original
from unicorn.arm_const import UC_ARM_REG_SP

def setup():
 a=Original('btNeoP.exe');ctrl=0x730000;ui=0x750000
 a.word(0xb5a70,ctrl);a.word(ctrl+0x2cbc,0x740000);a.word(0x740000,0x760000)
 a.word(ctrl+0x2ccc,ui);a.word(ctrl+0x2ce0,0x770000);a.word(ctrl+0x2cd4,0x720000)
 a.word(ctrl+0x2cdc,0x780000);a.word(ctrl+0x2cd8,0x790000)
 a.u.mem_write(ctrl+0xd14,b'\x01');a.u.mem_write(ctrl+0xd17,b'\x01');a.u.mem_write(ctrl+0xd1c,b'\xff')
 a.u.mem_write(ctrl+0xcb4,b'\x01');a.u.mem_write(ctrl+0x9c0+0x41,b'\x01')
 for va in (0x5c32c,0x5c33c,0x5f4c4,0x5c72c):a.hooks[va]=lambda args:0
 a.hooks[0x5c810]=lambda args:a.u.mem_write(args[0],bytes(a.u.mem_read(args[1],args[2])))
 a.hooks[0x5c640]=lambda args:a.u.mem_write(args[0],bytes([args[1]&255])*args[2])
 commands=[]
 def module(args):
  sp=a.u.reg_read(UC_ARM_REG_SP)
  commands.append({'id':hex(args[2]),'logical_arguments':args[3],'first_stack_words':list(struct.unpack('<II',bytes(a.u.mem_read(sp,8))))})
  return 0
 a.hooks[0x88b04]=module
 return a,ctrl,ui,commands

cases=[]
for state,expected in ((255,5),(2,5),(1,6),(0,6)):
 a,ctrl,ui,commands=setup();a.word(0x710830,ctrl);a.u.mem_write(ui+0x2420,bytes([state]));a.hooks[0x76ee4]=lambda args:1
 a.run(0x2ee24,0x710000,2)
 assert [(c['id'],c['first_stack_words']) for c in commands]==[('0x33',[expected,1]),('0x33',[expected,0])]
 cases.append({'case':'factory play/pause toggle','owner_play_state':state,'key':expected,'commands':commands,'passed':True})
for field in (0xd14,0xd17,0x9c0+0x41):
 a,ctrl,ui,commands=setup();a.u.mem_write(ctrl+field,b'\0');a.word(0x710830,ctrl);a.hooks[0x76ee4]=lambda args:1
 a.run(0x2ee24,0x710000,2);assert not commands
 cases.append({'case':'factory playback rejected by original gate','zero_field':hex(field),'passed':True})
for service,offset in ((3,0x41),(5,0x43)):
 for status,value in ((0,1),(3,0)):
  a,ctrl,ui,commands=setup();a.u.mem_write(ctrl+0x9c0+offset,bytes([1-value]));
  # Existing driver/UI side effects remain mocked. Actual notification branch,
  # selected-slot calculation and service flag writes execute original code.
  for va in (0x6afb0,0x865f0,0x78630,0x8265c,0x8771c):a.hooks[va]=lambda args:0
  a.run(0x72a64,0,0x500001,status,service)
  observed=bytes(a.u.mem_read(ctrl+0x9c0+offset,1))[0]
  assert observed==value
  cases.append({'case':'original service notification changes selected profile flag','service':service,'status':status,'profile_offset':hex(offset),'value':observed,'passed':True})

report={'binary_sha256':hashlib.sha256((ROOT/'My Device/DiskA/application/BT/btNeoP.exe').read_bytes()).hexdigest(),'original_functions':['0x2ee24','0x69770','0x65480','0x66734','0x72a64'],'cases':cases,'limitations':['Owner state and service callbacks supplied as synthetic fixtures.','OS locks, allocation/memory routines, secondary UI/service side effects and terminal module submission are intercepted.','No proof of physical profile negotiation, command acknowledgement or speaker audio.','Service ids remain numerical here; human profile names require separate protocol evidence.']}
(HERE/'recovered-contract-validation.json').write_text(json.dumps(report,indent=2))
print(f'{len(cases)} original ARM cases passed: playback toggle/gates and live service-state flags')
