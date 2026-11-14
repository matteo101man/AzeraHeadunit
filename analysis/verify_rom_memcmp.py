"""Confirm recovered COREDLL ordinal 1043 behavior using isolated ARM emulation."""
from pathlib import Path
import sys,json
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_LR
pe=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'))
symbol=next(s for s in pe.DIRECTORY_ENTRY_EXPORT.symbols if s.ordinal==1043);assert symbol.name==b'memcmp'
results=[]
for second in [b'B000FF\n',b'C000FF\n']:
    u=Uc(UC_ARCH_ARM,UC_MODE_ARM);base=pe.OPTIONAL_HEADER.ImageBase;blob=pe.get_memory_mapped_image()
    u.mem_map(base,(len(blob)+4095)&~4095);u.mem_write(base,blob);u.mem_map(0x700000,0x10000)
    u.mem_write(0x700000,b'B000FF\n');u.mem_write(0x700100,second)
    for reg,value in [(UC_ARM_REG_R0,0x700000),(UC_ARM_REG_R1,0x700100),(UC_ARM_REG_R2,7),(UC_ARM_REG_SP,0x70fff0),(UC_ARM_REG_LR,0x700800)]:u.reg_write(reg,value)
    ended=[]
    def hook(u,address,size,data):ended.append(True);u.emu_stop()
    u.hook_add(UC_HOOK_CODE,hook,begin=0x700800,end=0x700800)
    u.emu_start(base+symbol.address,0,count=10000);assert ended
    result=u.reg_read(UC_ARM_REG_R0);assert (result==0)==(second==b'B000FF\n')
    results.append(dict(equal=second==b'B000FF\n',return_value=hex(result),passed=True))
report=dict(export_ordinal=1043,name='memcmp',method='Recovered ARM code, isolated buffer comparisons',cases=results)
(ROOT/'analysis/firmware/coredll-memcmp-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
