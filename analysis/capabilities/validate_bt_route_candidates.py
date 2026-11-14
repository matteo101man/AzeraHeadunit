"""Execute original LibSystem request exports offline; capture their packet bytes."""
from pathlib import Path
import sys,struct,json,hashlib
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
original=next((ROOT/'My Device').rglob('LibSystem.dll'))
pe=pefile.PE(str(original));base=pe.OPTIONAL_HEADER.ImageBase
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def run(export,arg):
    u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(base,0x10000);u.mem_write(base,pe.get_memory_mapped_image())
    u.mem_map(0x400000,0x20000);u.mem_map(0x500000,0x1000)
    u.mem_write(0x10708c,struct.pack('<I',0x500000))
    u.reg_write(UC_ARM_REG_SP,0x410000);u.reg_write(UC_ARM_REG_LR,0x500100);u.reg_write(UC_ARM_REG_R0,arg)
    packets=[];done=[]
    def hook(u,address,size,_):
        if address==0x500000:
            a=[u.reg_read(r) for r in regs]
            packets.append({'device':a[0],'function':a[1],'payload':bytes(u.mem_read(a[3],a[2])).hex()})
            u.reg_write(UC_ARM_REG_R0,1);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
        elif address==0x500100:done.append(True);u.emu_stop()
    u.hook_add(UC_HOOK_CODE,hook)
    address=base+next(s.address for s in pe.DIRECTORY_ENTRY_EXPORT.symbols if s.name and s.name.decode()==export)
    u.emu_start(address,0,count=10000);assert done
    return {'export':export,'argument':arg,'packets':packets}
cases=[run('lSystemRequestDispChange',x) for x in (4,0x20)]+[run('lSystemSendUserChoice',x) for x in (2,3,0x20)]
assert cases[0]['packets']==[{'device':0xd4,'function':0x81,'payload':'0304'}]
assert cases[1]['packets']==[{'device':0xd4,'function':0x81,'payload':'0320'}]
for case,payload in zip(cases[2:],('01','02','00')):
    assert case['packets']==[{'device':0xd4,'function':0x62,'payload':payload}]
report={'passed':True,'method':'Original ARM exports, intercepted lCommSendData only; no car or MICOM emulation',
        'original':str(original.relative_to(ROOT)),'sha256':hashlib.sha256(original.read_bytes()).hexdigest(),
        'cases':cases,'audioRoutingVerified':False}
(ROOT/'analysis/capabilities/bluetooth-routing-candidate-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
