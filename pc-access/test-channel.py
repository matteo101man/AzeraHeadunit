"""Actual ARM channel vs independent Python HKDF/AEAD; negative lifecycle cases."""
from pathlib import Path
import hashlib,hmac,json,secrets,struct,subprocess,sys
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
ROOT=Path(__file__).resolve().parents[1];HERE=Path(__file__).resolve().parent;OUT=HERE/'build/channel';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
source='#include "../../channel.c"\nstatic AZPC_CHANNEL context;\nuint32_t Begin(const uint8_t*k,const uint8_t*t,const uint8_t*p){return azpc_channel_begin(&context,k,t,p,0);}\nuint32_t Send(const uint8_t*p,uint32_t n,uint8_t*out,uint32_t*size){return azpc_seal(&context,out,size,p,n);}\nuint32_t Receive(const uint8_t*p,uint32_t n,uint8_t*out,uint32_t*size){return azpc_open(&context,out,size,p,n);}\nuint32_t Ready(void){return context.ready;}\n'
(OUT/'harness.c').write_text(source)
(OUT/'layout.ld').write_text('ENTRY(Begin)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';archive=ROOT/'carplay-ce/build/crypto/libazera-crypto.a'
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-c',OUT/'harness.c','-o',OUT/'harness.o'],[zig,'build-exe',OUT/'harness.o',archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Begin','-femit-bin='+str(OUT/'harness.elf')]]:
 r=subprocess.run(list(map(str,cmd)),capture_output=True);assert not r.returncode,r.stderr.decode()
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x800000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def call(name,*args):
 for reg,v in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3],list(args)+[0]*4):u.reg_write(reg,v)
 u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x800000);u.emu_start(symbols[name],0x800000,count=100000000)
 assert u.reg_read(UC_ARM_REG_PC)==0x800000,'ARM call exceeded bound'
 return u.reg_read(UC_ARM_REG_R0)
key=secrets.token_bytes(32);transcript=b'AZPC0001'+secrets.token_bytes(64)
def begin(k=key,t=transcript,bad=False):
 proof=hmac.digest(k,t+b'P','sha512');proof=bytes([proof[0]^1])+proof[1:] if bad else proof
 u.mem_write(0x600000,k);u.mem_write(0x600100,t);u.mem_write(0x600200,proof);return call('Begin',0x600000,0x600100,0x600200)
def derive(info):return HKDF(algorithm=hashes.SHA512(),length=32,salt=transcript,info=info).derive(key)
tx,rx=derive(b'AZPC CE to PC v1'),derive(b'AZPC PC to CE v1')
assert not begin();assert call('Ready')==1
sizes=[0,1,19,4096,32768]
for seq,size in enumerate(sizes):
 plain=bytes((i*37+seq)%256 for i in range(size));u.mem_write(0x610000,plain or b'\0')
 assert not call('Send',0x610000,size,0x620000,0x630000)
 n=struct.unpack('<I',u.mem_read(0x630000,4))[0];frame=bytes(u.mem_read(0x620000,n));header=struct.pack('<IQ',size,seq)
 assert frame[:12]==header and ChaCha20Poly1305(tx).decrypt(bytes(4)+header[4:],frame[12:],header)==plain
 incoming=header+ChaCha20Poly1305(rx).encrypt(bytes(4)+header[4:],plain,header);u.mem_write(0x640000,incoming)
 assert not call('Receive',0x640000,len(incoming),0x650000,0x630000)
 assert bytes(u.mem_read(0x650000,size))==plain
groups=['ARM/Python HKDF and AEAD interop, empty to 32 KiB']
assert call('Receive',0x640000,len(incoming),0x650000,0x630000) and not call('Ready');assert not any(u.mem_read(0x650000,32768));groups.append('Replay closes session and erases plaintext')
for case in ['tag','sequence','oversize','truncated','direction']:
 assert not begin();p=b'authenticated command';h=struct.pack('<IQ',len(p),0);cipher=ChaCha20Poly1305(tx if case=='direction' else rx).encrypt(bytes(4)+h[4:],p,h);frame=bytearray(h+cipher)
 if case=='tag':frame[-1]^=1
 if case=='sequence':frame[4]=1
 if case=='oversize':frame[:4]=struct.pack('<I',32769)
 if case=='truncated':frame=frame[:-1]
 u.mem_write(0x640000,bytes(frame));assert call('Receive',0x640000,len(frame),0x650000,0x630000) and not call('Ready');assert not any(u.mem_read(0x650000,32768));groups.append(case+' rejected')
assert begin(bad=True) and not call('Ready');groups.append('Wrong peer proof rejected')
changed=b'AZPC0001'+secrets.token_bytes(64);assert not begin(t=changed);groups.append('Fresh transcript reconnect accepted')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=True,compiledARM=True,groups=groups,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [HERE/'channel.c',HERE/'channel.h',ROOT/'carplay-ce/crypto.c',Path(__file__)]},physicalTransportTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
