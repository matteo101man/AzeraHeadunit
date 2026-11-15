"""Real fixed-point ARM Opus interop with independently encoded FFmpeg packets."""
from pathlib import Path
import hashlib,json,math,shutil,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/opus-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
import numpy as np
source='''#include "../../opus-codec.c"
static CP_OPUS dec,enc;
static uint8_t dm[CP_OPUS_STATE_MAX] __attribute__((aligned(16))),em[CP_OPUS_STATE_MAX] __attribute__((aligned(16)));
void*memcpy(void*d,const void*s,unsigned n){unsigned i;for(i=0;i<n;i++)((unsigned char*)d)[i]=((const unsigned char*)s)[i];return d;}
void*memset(void*d,int x,unsigned n){unsigned i;for(i=0;i<n;i++)((unsigned char*)d)[i]=(unsigned char)x;return d;}
void*memmove(void*d,const void*s,unsigned n){unsigned i;if(d<s)return memcpy(d,s,n);for(i=n;i;i--)((unsigned char*)d)[i-1]=((const unsigned char*)s)[i-1];return d;}
int abs(int x){return x<0?-x:x;}
uint32_t Begin(void){return cp_opus_begin(&dec,dm,sizeof dm,5,48000,1,960,0)||cp_opus_begin(&enc,em,sizeof em,5,16000,1,320,1);}
uint32_t Decode(const uint8_t*p,uint32_t n,int16_t*out,uint32_t*samples){return cp_opus_decode(&dec,5,p,n,out,960,samples,0);}
uint32_t Encode(const int16_t*p,uint8_t*out,uint32_t*bytes){return cp_opus_encode(&enc,5,p,320,out,1275,bytes);}
uint32_t Conceal(int16_t*out,uint32_t*samples){return cp_opus_decode(&dec,5,0,0,out,960,samples,1);}
extern unsigned cp_opus_alloc_attempts;
uint32_t Stop(void){uint32_t i;cp_opus_stop(&dec);cp_opus_stop(&enc);for(i=0;i<sizeof dm;i++)if(dm[i]||em[i])return 1;return cp_opus_alloc_attempts;}
'''
(OUT/'harness.c').write_text(source);(OUT/'layout.ld').write_text('ENTRY(Begin)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';archive=Path(json.loads((HERE/'build/opus/build.json').read_text())['archive'])
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-c',OUT/'harness.c','-o',OUT/'harness.o'],[zig,'build-exe',OUT/'harness.o',archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Begin','-femit-bin='+str(OUT/'harness.elf')]]:
 r=subprocess.run(list(map(str,cmd)),capture_output=True);assert not r.returncode,r.stderr.decode()[-6000:]
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x1000000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def call(name,*args):
 for reg,v in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3],list(args)+[0]*4):u.reg_write(reg,v)
 u.reg_write(UC_ARM_REG_SP,0xfff000);u.reg_write(UC_ARM_REG_LR,0x1000000);u.emu_start(symbols[name],0x1000000,count=300000000)
 assert u.reg_read(UC_ARM_REG_PC)==0x1000000,name+' exceeded instruction budget'
 return u.reg_read(UC_ARM_REG_R0)
ffmpeg=shutil.which('ffmpeg');assert ffmpeg
def ff(args):
 r=subprocess.run([ffmpeg,'-v','error',*map(str,args)],capture_output=True);assert not r.returncode,r.stderr.decode();return r.stdout
ff(['-f','lavfi','-i','sine=frequency=440:sample_rate=16000:duration=0.16','-ac','1','-c:a','libopus','-application','voip','-frame_duration','20','-b:a','24k','-vbr','off','-y',OUT/'reference.ogg'])
def packets(data):
 out=[];partial=bytearray();at=0
 while at<len(data):
  assert data[at:at+4]==b'OggS';count=data[at+26];laces=data[at+27:at+27+count];pos=at+27+count
  for n in laces:
   partial.extend(data[pos:pos+n]);pos+=n
   if n<255:out.append(bytes(partial));partial.clear()
  at=pos
 assert not partial;return out
raw=(OUT/'reference.ogg').read_bytes();all_packets=packets(raw);audio=all_packets[2:];preskip=struct.unpack_from('<H',all_packets[0],10)[0]
reference=ff(['-c:a','libopus','-i',OUT/'reference.ogg','-ar','48000','-ac','1','-f','s16le','-'])
assert not call('Begin');decoded=bytearray();encoded=[]
for i,p in enumerate(audio):
 u.mem_write(0x800000,p);assert not call('Decode',0x800000,len(p),0x810000,0x820000)
 assert struct.unpack('<I',u.mem_read(0x820000,4))[0]==960;decoded.extend(u.mem_read(0x810000,1920))
 tone=struct.pack('<320h',*[int(6000*math.sin(2*math.pi*440*(i*320+j)/16000)) for j in range(320)])
 u.mem_write(0x830000,tone);assert not call('Encode',0x830000,0x840000,0x820000)
 n=struct.unpack('<I',u.mem_read(0x820000,4))[0];assert 0<n<=1275;encoded.append(bytes(u.mem_read(0x840000,n)))
actual=np.frombuffer(decoded,dtype='<i2').astype('int32')[preskip:preskip+len(reference)//2];expected=np.frombuffer(reference,dtype='<i2').astype('int32');diff=int(np.max(np.abs(actual-expected)));assert diff<=12,diff
assert not call('Conceal',0x810000,0x820000);assert struct.unpack('<I',u.mem_read(0x820000,4))[0]==960
def crc(data):
 v=0
 for byte in data:
  v^=byte<<24
  for _ in range(8):v=((v<<1)^0x04c11db7 if v&0x80000000 else v<<1)&0xffffffff
 return v
def page(packet,seq,granule,flags):
 laces=bytes([255]*(len(packet)//255)+[len(packet)%255]);header=b'OggS'+bytes([0,flags])+struct.pack('<QIII',granule,0x415a4552,seq,0)+bytes([len(laces)])+laces;data=bytearray(header+packet);struct.pack_into('<I',data,22,crc(data));return bytes(data)
head=b'OpusHead'+bytes([1,1])+struct.pack('<HIhB',0,16000,0,0);tags=b'OpusTags'+struct.pack('<I',5)+b'Azera'+struct.pack('<I',0)
ogg=page(head,0,0,2)+page(tags,1,0,0)
for i,p in enumerate(encoded):ogg+=page(p,i+2,(i+1)*960,4 if i==len(encoded)-1 else 0)
(OUT/'arm-encoded.ogg').write_bytes(ogg);pcm=ff(['-i',OUT/'arm-encoded.ogg','-ar','16000','-ac','1','-f','s16le','-']);signal=np.frombuffer(pcm,dtype='<i2').astype(float);assert len(signal)==len(encoded)*320 and np.sqrt(np.mean(signal**2))>1000
frequency=float(np.argmax(np.abs(np.fft.rfft(signal[320:])))*16000/len(signal[320:]));assert abs(frequency-440)<15,frequency
assert not call('Stop')
report=dict(passed=True,compiledARM=True,sourceVersion='Opus 1.5.2 fixed-point',decodedPackets=len(audio),encodedPackets=len(encoded),decoderSampleRate=48000,encoderSampleRate=16000,channels=1,encoderFrameSamples=320,independentFFmpegDecodeMaxDifference=diff,independentEncoderToneHz=frequency,lossConcealmentTested=True,stateErasedOnStop=True,physicalPerformanceMeasured=False,CarPlayCodecAdvertised=False)
report['heapAllocationAttempts']=0
report['archiveSHA256']=hashlib.sha256(archive.read_bytes()).hexdigest()
report['sourceSHA256']={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [Path(__file__),HERE/'opus-codec.c',HERE/'opus-codec.h',HERE/'build-opus.py',HERE/'opus-port/include/custom_support.h']}
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
