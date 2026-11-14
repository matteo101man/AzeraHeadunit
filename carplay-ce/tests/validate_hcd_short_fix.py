"""Execute original and candidate receive-decision instructions as ARM.

This is a real instruction-fragment test, not a native HCD session. Native
structures are explicit fixtures; caller state comes from Ghidra's original
9a34 disassembly and the captured original-driver DMA/receive trace.
"""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'carplay-ce';OUT=HERE/'build/hcd-short-fix'
subprocess.run([sys.executable,str(HERE/'build-hcd-short-fix.py')],check=True,capture_output=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_R4,UC_ARM_REG_R5,UC_ARM_REG_R6,UC_ARM_REG_R7,UC_ARM_REG_R8,UC_ARM_REG_R9,UC_ARM_REG_R10,UC_ARM_REG_R11,UC_ARM_REG_R12,UC_ARM_REG_SP,UC_ARM_REG_LR
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_R4,UC_ARM_REG_R5,UC_ARM_REG_R6,UC_ARM_REG_R7,UC_ARM_REG_R8,UC_ARM_REG_R9,UC_ARM_REG_R10,UC_ARM_REG_R11,UC_ARM_REG_R12,UC_ARM_REG_SP,UC_ARM_REG_LR]
original=ROOT/'analysis/firmware/os-extracted/fs/Windows/musbhcd.dll';candidate=OUT/'musbhcd-short-candidate.dll'
def vm(path):
 p=pefile.PE(str(path));u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
 u.mem_map(0xc08c0000,0x20000);u.mem_write(0xc08c0000,p.get_memory_mapped_image())
 u.mem_map(0x200000,0x3000);return u
old,new=vm(original),vm(candidate)
D,R=0x200100,0x201100
def run(u,total,prior,count,mps):
 for i,reg in enumerate(REGS):u.reg_write(reg,0x90000000+i*17)
 u.reg_write(UC_ARM_REG_R6,D);u.reg_write(UC_ARM_REG_R9,R)
 u.mem_write(D,bytes(0x80));u.mem_write(R-16,b'\xa5'*36);u.mem_write(R,bytes(4))
 for offset,value in [(0x18,total),(0x1c,prior),(0x20,count),(0x2c,mps)]:u.mem_write(D+offset,struct.pack('<I',value))
 before={r:u.reg_read(r) for r in REGS}
 u.emu_start(0xc08c9c20,0xc08c9c48,count=40)
 result=struct.unpack('<I',u.mem_read(R,4))[0]
 assert struct.unpack('<I',u.mem_read(D+0x1c,4))[0]==prior+count
 assert bytes(u.mem_read(R-16,16))==b'\xa5'*16 and bytes(u.mem_read(R+4,16))==b'\xa5'*16
 assert all(u.reg_read(r)==v for r,v in before.items() if r not in [UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3])
 return result
cases=[]
for mps in [8,16,32,64,512]:
 for count in [0,1,mps-1,mps,mps*2]:
  for prior in [0,mps,4096]:
   for total in sorted({prior+count,prior+count+1,prior+count+32768}):
    expected=int(prior+count<total and count>=mps)
    assert run(new,total,prior,count,mps)==expected
    baseline=int(prior+count<total and count!=0)
    assert run(old,total,prior,count,mps)==baseline
    cases.append((mps,count,prior,total))
rng=random.Random(0x415a5258)
for _ in range(1000):
 mps=rng.choice([8,16,32,64,512]);count=rng.randrange(32769);prior=rng.randrange(32769);total=prior+count+rng.randrange(3)
 assert run(new,total,prior,count,mps)==int(prior+count<total and count>=mps)
 cases.append((mps,count,prior,total))
assert run(old,32768,0,1,512)==1 and run(new,32768,0,1,512)==0
# Execute the original RX DMA policy selection as well. Mode0 keeps packet
# completion observable instead of arming a count larger than the packet.
policy_cases=0
for packet in [0,1,31,64,511,512]:
 for maximum in [8,16,32,64,512]:
  for remaining in sorted({packet,packet+1,32768}):
   for u,patched in [(old,False),(new,True)]:
    u.reg_write(UC_ARM_REG_R0,remaining);u.reg_write(UC_ARM_REG_R4,packet);u.reg_write(UC_ARM_REG_R7,maximum);u.reg_write(UC_ARM_REG_R8,0)
    u.emu_start(0xc08c6624,0xc08c6630,count=4)
    assert u.reg_read(UC_ARM_REG_R8)==(0 if patched else int(packet>=maximum and remaining>packet))
   policy_cases+=1
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=True,ARMInstructionCases=len(cases),originalOneByteContinuation=1,candidateOneByteContinuation=0,
 RXDMAPolicyCases=policy_cases,RXDMAMode0PerPacket=True,
 filledRequestsFinish=True,fullPacketsContinue=True,zeroPacketsFinish=True,registerAndMemoryGuardsVerified=True,
 sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [original,candidate,OUT/'emulator-only-short-fix.nb0',OUT/'build.json',HERE/'build-hcd-short-fix.py',Path(__file__)]},
 nativeSessionTested=False,physicalDeviceTested=False,scope='Original and candidate ARM receive-decision and DMA-policy fragments only. Native runtime proof is separate; physical throughput remains open.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
