"""Regression test: catch original unaligned word read, verify corrected build."""
from pathlib import Path
import importlib.util,json
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('firmware_tests',Path(__file__).with_name('validate.py'));tests=importlib.util.module_from_spec(spec);spec.loader.exec_module(tests)
from unicorn import UC_HOOK_MEM_READ,UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_PC
results=[]
for version,path in [('v1',ROOT/'analysis/samples/AzeraFirmwareRead-v1.exe'),('v3',ROOT/'usb-firmware/AzeraFirmwareRead/AzeraFirmwareRead.exe')]:
    device=tests.Reader('prefixfull',exe=path);device.requirealignment=False
    device.config=bytearray((ROOT/'Azera-firmware-backup/Run00000001/config-sector.bin').read_bytes())
    faults=[]
    def readhook(u,access,address,size,value,data):
        if size in (2,4,8) and address%min(size,4):
            faults.append(dict(address=hex(address),bytes=size,pc=hex(u.reg_read(UC_ARM_REG_PC))));u.emu_stop()
    device.u.hook_add(UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE,readhook)
    device.u.emu_start(device.entry,0,count=20000000)
    if version=='v1':assert faults and any(p.endswith('config-sector.bin') for p in device.files)
    else:assert not faults and device.exited
    results.append(dict(version=version,unaligned_reads=faults,exited=device.exited,passed=True))
report=dict(method='Actual ARM code with strict read alignment checks; actual returned config-sector fixture; simulated prefix-output write failure',cases=results)
(ROOT/'usb-firmware/alignment-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
