"""Execute original audioin.dll volume exports without substituting API hooks."""
from pathlib import Path
import hashlib,json,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_MEM_WRITE,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
path=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/audioin.dll'
pe=pefile.PE(str(path));base=pe.OPTIONAL_HEADER.ImageBase;raw=pe.get_memory_mapped_image()
exports={s.name.decode():base+s.address for s in pe.DIRECTORY_ENTRY_EXPORT.symbols if s.name}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(base,(len(raw)+4095)&~4095);cpu.mem_write(base,raw);cpu.mem_map(0x700000,0x20000)
writes=[];pcs=[]
cpu.hook_add(UC_HOOK_MEM_WRITE,lambda u,access,address,size,value,data:writes.append((address,size,value)))
cpu.hook_add(UC_HOOK_CODE,lambda u,address,size,data:pcs.append(address))
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3);cases=[]
for name in ('lhs_audioinGetVolume','lhs_audioinSetVolume'):
 entry=exports[name]
 for context in (0,0x700000):
  for value in (0,1,64,256,1024,0xffffffff,0x700400):
   cpu.mem_write(0x700000,b'\xa5'*2048);before=bytes(cpu.mem_read(0x700000,2048));writes.clear();pcs.clear()
   for reg,arg in zip(regs,(context,value,0x700400,0x12345678)):cpu.reg_write(reg,arg)
   cpu.reg_write(UC_ARM_REG_SP,0x71ff00);cpu.reg_write(UC_ARM_REG_LR,0x71fff0)
   cpu.emu_start(entry,0x71fff0,count=32)
   assert cpu.reg_read(UC_ARM_REG_PC)==0x71fff0
   assert cpu.reg_read(UC_ARM_REG_R0)==(1001 if not context else 0)
   assert not writes and bytes(cpu.mem_read(0x700000,2048))==before
   assert all(entry<=pc<entry+20 for pc in pcs)
   cases.append({'export':name,'context':context,'argument':value,'result':cpu.reg_read(UC_ARM_REG_R0),'executedAddresses':[hex(p) for p in pcs]})
report={'passed':True,'originalARMExecuted':True,'caseCount':len(cases),'exports':{n:hex(exports[n]) for n in ('lhs_audioinGetVolume','lhs_audioinSetVolume')},'writesObserved':0,
 'scope':'Original audioin.dll volume exports only: non-null context returns success without any memory write, API call or branch out of the tiny export. Does not establish whether a different hardware gain API exists.',
 'originalSHA256':hashlib.sha256(path.read_bytes()).hexdigest(),'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'cases':cases}
(HERE/'microphone-gain-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','writesObserved','exports')}))
