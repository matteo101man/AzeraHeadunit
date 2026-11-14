"""Execute supplied original SpeechPAK ARM wrappers against bounded fake vtables.
This tests wrapper ABI only. It does not synthesize speech or claim a wake result.
"""
import sys, json, struct, hashlib
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "analysis/collector-tools"))
import pefile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC
DLL = ROOT / "My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll"
pe = pefile.PE(str(DLL)); base = pe.OPTIONAL_HEADER.ImageBase
REGS = [UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3]
OBJ, VT, OUT, SLOT, WORDS, WRAPPED, CONTEXT, RESULT = [0x20000000 + i * 0x100 for i in range(8)]
TARGET, DONE = 0x30000000, 0x30000100

def run(entry, args, method_offset, receiver_adjust, callback, wrapped=False):
    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    image = pe.get_memory_mapped_image()
    uc.mem_map(base, (len(image)+4095)&~4095); uc.mem_write(base, image)
    uc.mem_map(0x20000000, 0x10000); uc.mem_map(0x30000000, 0x1000)
    uc.mem_map(0x40000000, 0x10000)
    def put(a, v): uc.mem_write(a, struct.pack("<I", v))
    put(OBJ, VT); put(VT+method_offset, TARGET)
    put(VT+receiver_adjust, 0)
    put(WRAPPED, OBJ); put(WRAPPED+4, CONTEXT)
    if wrapped: args = [WRAPPED]
    for r, v in zip(REGS, args): uc.reg_write(r, v)
    uc.reg_write(UC_ARM_REG_SP, 0x40008000); uc.reg_write(UC_ARM_REG_LR, DONE)
    observed = []
    def hook(machine, address, size, user):
        if address == TARGET:
            a = [machine.reg_read(r) for r in REGS]; observed.append(a)
            ret = callback(machine, a, put)
            machine.reg_write(UC_ARM_REG_R0, ret)
            machine.reg_write(UC_ARM_REG_PC, machine.reg_read(UC_ARM_REG_LR))
        elif address == DONE: machine.emu_stop()
    uc.hook_add(UC_HOOK_CODE, hook)
    uc.emu_start(entry, DONE+4, count=500)
    return uc, observed

cases = []
uc, seen = run(0x10004B34, [OBJ, SLOT, WORDS, 2], 0xC, 0x54, lambda u,a,p: 0)
assert seen == [[OBJ, SLOT, WORDS, 2]]
cases.append({"case":"AddWordsToSlot", "args":["developer", "slot UTF8", "char-pointer array", "pointer count"], "passed":True})
uc, seen = run(0x10004784, [], 0x14, 0x54, lambda u,a,p: 0, wrapped=True)
assert seen[0][0:2] == [OBJ, CONTEXT]
cases.append({"case":"DlgRun", "args":["wrapped dialog handle"], "internal_args":["developer object", "dialog context"], "passed":True})
uc, seen = run(0x1000489C, [OBJ, OUT], 0, 0x28, lambda u,a,p: RESULT)
assert struct.unpack("<I", uc.mem_read(OUT,4))[0] == RESULT and uc.reg_read(UC_ARM_REG_R0)==0
cases.append({"case":"ResBorrowUserChoice", "args":["result", "output borrowed string pointer"], "passed":True})
def slot_result(u, a, put):
    assert a == [OBJ, SLOT, OUT, WORDS]
    put(OUT, RESULT); put(WORDS, 1); return 0
uc, seen = run(0x100049BC, [OBJ, SLOT, OUT, WORDS], 4, 0x28, slot_result)
assert struct.unpack("<I", uc.mem_read(OUT,4))[0] == RESULT
cases.append({"case":"ResBorrowSlotStringValue", "args":["result", "slot UTF8", "output borrowed char-pointer array", "output value count"], "passed":True})
# Public constructor forwarding test: stop at the real internal constructor,
# return a deliberate failure, and verify original cleanup/error propagation.
uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
image = pe.get_memory_mapped_image()
uc.mem_map(base, (len(image)+4095)&~4095); uc.mem_write(base,image)
uc.mem_map(0x20000000,0x10000); uc.mem_map(0x30000000,0x1000); uc.mem_map(0x40000000,0x10000)
constructor_args = [0x20001000+i*0x100 for i in range(11)]
for reg, value in zip(REGS,constructor_args[:4]): uc.reg_write(reg,value)
stack = 0x40008000
for i,value in enumerate(constructor_args[4:]): uc.mem_write(stack+i*4,struct.pack("<I",value))
uc.reg_write(UC_ARM_REG_SP,stack); uc.reg_write(UC_ARM_REG_LR,DONE)
constructor_seen=[]
def ctor_hook(u,address,size,user):
    ret=None
    if address==0x100092E4: ret=0
    elif address==0x10004D98:
        u.mem_write(u.reg_read(UC_ARM_REG_R0),struct.pack("<I",0x20003000)); ret=0
    elif address==0x10009290: ret=0x20004000
    elif address==0x10008C44:
        a=[u.reg_read(r) for r in REGS]
        sp=u.reg_read(UC_ARM_REG_SP)
        a+=list(struct.unpack("<6I",u.mem_read(sp,24)))
        constructor_seen.append(a); ret=0x55
    elif address==0x10008834: ret=0
    elif address==DONE: u.emu_stop(); return
    if ret is not None:
        u.reg_write(UC_ARM_REG_R0,ret); u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
uc.hook_add(UC_HOOK_CODE,ctor_hook)
uc.emu_start(0x10004454,DONE+4,count=2000)
expected=[0x20004000,0x20003000,*constructor_args[:2],*constructor_args[4:10]]
assert constructor_seen==[expected], (constructor_seen,expected)
assert uc.reg_read(UC_ARM_REG_R0)==0x55
assert struct.unpack("<I",uc.mem_read(constructor_args[10],4))[0]==0
cases.append({"case":"CreateSpeechPAK constructor forwarding and deliberate failure cleanup", "passed":True,"public_argument_count":11,"scope":"Constructor internal engine replaced by deliberate error; no model initialized"})

report={"original_dll_sha256":hashlib.sha256(DLL.read_bytes()).hexdigest(), "scope":"Original ARM wrapper ABI only, no recognizer/model execution, microphone, IPC or wake event", "cases":cases}
out=Path(__file__).with_name("nuance-wrapper-abi-results.json")
out.write_text(json.dumps(report,indent=2),encoding="utf-8")
print(json.dumps(report,indent=2))
