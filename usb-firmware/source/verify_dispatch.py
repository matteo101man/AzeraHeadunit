"""Run the recovered driver's IOCTL dispatcher with mocked handle/read primitives."""
from pathlib import Path
import sys,struct,json
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_PC,UC_ARM_REG_LR
pe=pefile.PE(str(ROOT/'Azera-platform-backup/Run00000001/Windows/moviDisk.dll'))
results=[]
for failure in (False,True):
    u=Uc(UC_ARCH_ARM,UC_MODE_ARM);base=pe.OPTIONAL_HEADER.ImageBase;image=pe.get_memory_mapped_image()
    u.mem_map(base,(len(image)+4095)&~4095);u.mem_write(base,image);u.mem_map(0x700000,0x20000)
    stack=0x71ff00;request=0x700100;disk=0x700200;read=[];errors=[];ended=[]
    u.mem_write(request,struct.pack('<7I',0xf0000bff,1,1,0xdeadbeef,0,0x701000,512))
    u.mem_write(stack,struct.pack('<4I',0,0,0x700300,0))
    for reg,value in [(UC_ARM_REG_R0,disk),(UC_ARM_REG_R1,2),(UC_ARM_REG_R2,request),(UC_ARM_REG_R3,28),(UC_ARM_REG_SP,stack),(UC_ARM_REG_LR,0x710000)]:u.reg_write(reg,value)
    def hook(u,addr,size,data):
        if addr==0x710000:ended.append(True);u.emu_stop();return
        if addr==0x1000d750:raise AssertionError('Driver reached write primitive')
        ret=0
        if addr==0x1000de38:ret=1 # Validate open driver context.
        elif addr==0x10015ca0:ret=0 # Disable debug output.
        elif addr==0x1000d290:
            assert u.reg_read(UC_ARM_REG_R0)==disk and u.reg_read(UC_ARM_REG_R1)==request
            read.append(True);u.mem_write(request+12,struct.pack('<I',27 if failure else 0));ret=27 if failure else 0
        elif addr==0x1000ef9c:errors.append(u.reg_read(UC_ARM_REG_R0)) # SetLastError wrapper.
        else:return
        u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    u.hook_add(UC_HOOK_CODE,hook)
    u.emu_start(0x1000ea10,0,count=100000)
    assert ended and read==[True]
    assert u.reg_read(UC_ARM_REG_R0)==(0 if failure else 1)
    assert errors==([27] if failure else [])
    results.append(dict(read_failure=failure,dispatcher_return=u.reg_read(UC_ARM_REG_R0),write_primitive_reached=False,passed=True))
report=dict(method='Recovered moviDisk.dll ARM dispatcher execution; mocked handle/debug/read functions',cases=results)
(ROOT/'usb-firmware/driver-dispatch-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
