"""Production ARM credit receiver + gain core, Java/Swift byte interoperability."""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent;BUILD=HERE/'build/microphone-wire';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
header=ROOT/'phone-bridge/shared/microphone_stream.h';core=ROOT/'usb-sky-menu/source-replacement/runtime/microphone.c'
(BUILD/'harness.c').write_text(f'#include "{header.as_posix()}"\n#include "{core.as_posix()}"\n'+r'''
AMReceiver receiver;GM_MICROPHONE processor;GM_MIC_METER meter;
uint8_t request[16],frame[800],pcm[640];uint32_t captured;
void Entry(void){am_init(&receiver);gm_mic_init(&processor);captured=0;}
unsigned Begin(unsigned source,unsigned epoch){return am_begin(&receiver,source,epoch)&&gm_mic_activate(&processor,source,epoch)==GM_OK;}
unsigned Request(unsigned now){return am_request(&receiver,now,request);}
unsigned Receive(unsigned n,unsigned now){if(!am_receive(&receiver,frame,n,now,pcm,&captured))return 0;return gm_mic_process(&processor,receiver.source,receiver.epoch,receiver.received,pcm,320,captured,now)==GM_OK;}
unsigned Meter(unsigned now){return gm_mic_meter(&processor,now,&meter);}
unsigned Gain(unsigned gain){return gm_mic_gain(&processor,gain);}
void Stop(void){am_end(&receiver);gm_mic_stop(&processor);}
void Exhaust(void){receiver.issued=0xffffffffu;}
unsigned StateBytes(void){return sizeof receiver;}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args,**kwargs):
 r=subprocess.run([str(a) for a in args],capture_output=True,**kwargs)
 if r.returncode:raise RuntimeError(r.stderr.decode(errors='replace')[-4000:])
 return r.stdout
run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-c',BUILD/'harness.c','-o',BUILD/'harness.o'])
run([zig,'build-exe',BUILD/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for at,data in sections:cpu.mem_write(at,data)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ff00);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[name],0x8fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,name
 return cpu.reg_read(UC_ARM_REG_R0)
def read(name,n):return bytes(cpu.mem_read(symbols[name],n))
def frame(request,sequence,pcm):
 epoch,ticket,source=struct.unpack('<3I',request[4:]);return b'AZM1'+struct.pack('<7I',source,epoch,sequence,ticket,320,16000,640)+struct.pack('<320h',*pcm)
def receive(raw,now,n=None):cpu.mem_write(symbols['frame'],raw);return call('Receive',len(raw) if n is None else n,now)
def rejected(raw,now,n=None):
 before=(read('receiver',call('StateBytes')),read('processor',64),read('pcm',640),read('captured',4))
 assert receive(raw,now,n)==0
 assert before==(read('receiver',call('StateBytes')),read('processor',64),read('pcm',640),read('captured',4))
cases=[];vectors=[];expected=bytearray();rng=random.Random(0x415a4d31)
for source in (2,3):
 call('Entry');assert call('Begin',source,1)==1
 for sequence in range(1,33):
  now=10000+sequence*20;assert call('Request',now)==1;request=read('request',16)
  assert request==b'AZQ1'+struct.pack('<3I',1,sequence,source)
  pcm=[rng.randint(-32768,32767) for _ in range(320)];raw=frame(request,sequence,pcm)
  vectors.append(request+struct.pack('<I',sequence)+struct.pack('<320h',*pcm));expected.extend(raw)
  assert receive(raw,now+10)==1 and read('pcm',640)==raw[32:]
  assert call('Meter',now+10)==0 and struct.unpack('<11I',read('meter',44))[4:7]==(max(map(abs,pcm)),max(map(abs,pcm)),sum(map(abs,pcm))//320)
 cases.append('ARM source '+str(source)+' PCM framing and processing')
call('Entry');assert not call('Begin',1,1) and not call('Begin',2,0);assert call('Begin',2,1)
assert call('Request',100)==1;request=read('request',16);raw=frame(request,1,[-32768,32767]*160)
for index in list(range(12))+list(range(16,32)):
 changed=bytearray(raw);changed[index]^=128;rejected(bytes(changed),110)
changed=bytearray(raw);changed[12:16]=bytes(4);rejected(bytes(changed),110)
for n in (0,31,671,673,0xffffffff):rejected(raw,110,n)
rejected(raw,351);rejected(raw,99)
assert receive(raw,350)==1 and call('Meter',350)==0 and call('Meter',351)==2
rejected(raw,350)
cases.append('Fixed header fields, zero sequence, lengths, future/stale/replayed credit refuse without mutations; inclusive 250ms freshness')
call('Entry');call('Begin',2,1)
for i in range(4):assert call('Request',100)==1
before=read('request',16);assert not call('Request',100) and read('request',16)==before
old=frame(before,1,[123]*320);assert call('Request',351)==1
rejected(old,351)
call('Stop');assert not call('Begin',3,1) and call('Begin',3,2)
rejected(old,351);assert call('Request',400)==1
assert call('Gain',1024)==0 and receive(frame(read('request',16),1,[-8193,8193]*160),410)==1
assert call('Meter',410)==0
m=struct.unpack('<11I',read('meter',44));assert m[0]==3 and m[1]==2 and m[5]==32768 and m[7]==320
call('Stop');rejected(raw,410)
cases.append('Four-credit bounded window, expiration, source handover, stop and actual DSP clipping')
call('Entry');call('Begin',2,1);assert call('Request',0xfffffff0)==1
assert receive(frame(read('request',16),1,[8]*320),20)==1
call('Exhaust');assert not call('Request',21)
cases.append('Timer rollover and credit exhaustion')
java=ROOT/'phone-bridge/android/src/local/azera/bridge/MicrophoneWire.java'
(BUILD/'MicrophoneVectors.java').write_text(r'''
import java.io.*;import local.azera.bridge.MicrophoneWire;
public class MicrophoneVectors{public static void main(String[]args)throws Exception{DataInputStream in=new DataInputStream(System.in);byte[]row=new byte[660];while(in.read(row,0,1)==1){in.readFully(row,1,659);byte[]req=new byte[16];System.arraycopy(row,0,req,0,16);short[]pcm=new short[320];for(int i=0;i<320;i++)pcm[i]=(short)((row[20+i*2]&255)|((row[21+i*2]&255)<<8));System.out.write(MicrophoneWire.frame(MicrophoneWire.request(req),MicrophoneWire.u32(row,16),pcm));}}}
''')
jdk=Path('C:/Program Files/Microsoft/jdk-21.0.12.101-hotspot/bin')
run([jdk/'javac.exe','--release','11','-d',BUILD,java,BUILD/'MicrophoneVectors.java'])
assert run([jdk/'java.exe','-cp',BUILD,'MicrophoneVectors'],input=b''.join(vectors))==bytes(expected)
cases.append('Java encoder byte-for-byte matches independent PCM oracle and actual ARM receiver')
swift=ROOT/'phone-bridge/iphone/AzeraMicrophoneWire.swift'
(BUILD/'SwiftVectors.swift').write_text('''import Foundation
@main struct Vectors { static func main() throws {
 let data = Array(try FileHandle.standardInput.readToEnd() ?? Data())
 guard data.count % 660 == 0 else { fatalError("length") }; var output = Data()
 for at in stride(from: 0, to: data.count, by: 660) {
  let p = Array(data[at..<at+660]); let request = try AzeraMicrophoneWire.request(Array(p[0..<16]))
  var pcm: [Int16] = []; for i in 0..<320 { pcm.append(Int16(bitPattern: UInt16(p[20+i*2]) | UInt16(p[21+i*2]) << 8)) }
  output.append(contentsOf: try AzeraMicrophoneWire.frame(request, sequence: AzeraMicrophoneWire.u32(p,16), pcm: pcm))
 }; FileHandle.standardOutput.write(output)
} }
''')
linux=lambda p:str(p).replace('C:\\','/mnt/c/').replace('\\','/')
compiler='/opt/vphone/toolchains/swift-6.4.1-RELEASE-ubuntu24.04/usr/bin/swiftc'
run(['wsl','-d','VPhoneLab','--exec',compiler,linux(swift),linux(BUILD/'SwiftVectors.swift'),'-o',linux(BUILD/'swift-vectors')])
assert run(['wsl','-d','VPhoneLab','--exec',linux(BUILD/'swift-vectors')],input=b''.join(vectors))==bytes(expected)
cases.append('Swift encoder byte-for-byte matches independent PCM oracle and actual ARM receiver')
files=[header,core,core.with_suffix('.h'),core.parent/'protocol.h',java,swift,Path(__file__)]
report=dict(passed=True,compiledARM=True,javaSwiftCrossChecked=True,cases=cases,encodedVectors=len(vectors),PCMValuesCompared=len(vectors)*320,
 sourceSHA256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files},
 scope='Actual ARM credit receiver chained into production gain/meter, and real Java/Swift encoder binaries. Capture and network transport are separate evidence.',phoneTransportImplemented=False)
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
