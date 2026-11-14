"""Two separate ARM address spaces; simulated CE WM_COPYDATA marshalling boundary."""
from pathlib import Path
import sys,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
sys.path.insert(0,str(HERE))
from validate import Bridge
from execute_request_route import Original
from elftools.elf.elffile import ELFFile
import pefile
from unicorn.arm_const import *
owner=Bridge();client=Original('btNeoP.exe');BASE=0x300000;delta=BASE-0x10000
pe=pefile.PE(str(HERE/'candidate/AbProbe.exe'));image=bytearray(pe.get_memory_mapped_image())
for block in pe.DIRECTORY_ENTRY_BASERELOC:
    for entry in block.entries:
        if entry.type==3:struct.pack_into('<I',image,entry.rva,(struct.unpack_from('<I',image,entry.rva)[0]+delta)&0xffffffff)
with (HERE/'probe-build/build/collector.elf').open('rb') as f:
    elf=ELFFile(f);symbols={s.name:s['st_value']+delta for s in elf.get_section_by_name('.symtab').iter_symbols() if s.name}
client.u.mem_map(BASE,(len(image)+4095)&~4095);client.u.mem_write(BASE,bytes(image))
available=True;timeout=False;sequences=[]
def send(args):
    flags,milliseconds,resultptr=struct.unpack('<III',bytes(client.u.mem_read(client.u.reg_read(UC_ARM_REG_SP),12)))
    assert args[:3]==[0x444,0x4a,0] and flags==0 and milliseconds==250
    tag,length,pointer=struct.unpack('<III',bytes(client.u.mem_read(args[3],12)))
    payload=bytes(client.u.mem_read(pointer,length));sequences.append(struct.unpack('<6I',payload)[3])
    if timeout:return 0
    # A bounded independent owner mapping, not caller pointers in btNeo.
    owner.arm.u.mem_write(0x710000,payload)
    owner.arm.u.mem_write(0x710100,struct.pack('<III',tag,length,0x710000))
    owner.arm.run(owner.proc,0x444,0x4a,0,0x710100)
    client.word(resultptr,owner.arm.u.reg_read(UC_ARM_REG_R0));return 1
api={'FindWindowW':lambda args:0x444 if available else 0,'GetTickCount':lambda args:100,'SendMessageTimeout':send}
for dep in pe.DIRECTORY_ENTRY_IMPORT:
    for index,imp in enumerate(dep.imports):
        endpoint=0x7b0000+index*16;client.word(BASE+imp.address-0x10000,endpoint)
        client.hooks[endpoint]=api.get(imp.name.decode(),lambda args:0)
def invoke(op,arg=0):client.run(symbols['AbClient'],op,arg);return client.u.reg_read(UC_ARM_REG_R0)
assert invoke(0)==0x40000001
assert invoke(1)==1 and owner.peer.keys==[(5,1),(5,0)]
assert invoke(2)==1 and owner.peer.keys[-2:]==[(6,1),(6,0)]
assert sequences==[100,101,102]
available=False;before=len(sequences);assert invoke(1)==0 and len(sequences)==before
available=True;timeout=True;before=len(owner.commands);assert invoke(1)==0x80000000 and len(owner.commands)==before
assert len(sequences)==4 # No retry following uncertain delivery.
report={'passed':True,'cases':['separate caller/owner address spaces with copied fixed payload',
    'version handshake','compiled client play/pause -> compiled owner -> unchanged original ARM',
    'monotonic sequence under identical ticks','missing owner sends nothing','250ms timeout is unknown and never automatically retried'],
    'ce_marshalling_simulated':True,'native_ce_verified':False}
(HERE/'client-validation.json').write_text(json.dumps(report,indent=2)+'\n');print('6 compiled client/owner cases passed')
