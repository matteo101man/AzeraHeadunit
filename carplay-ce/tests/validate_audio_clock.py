"""Execute original Azera driver ARM to establish its playback clock contract."""
from pathlib import Path
import hashlib,json,struct,sys
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'carplay-ce/build/audio-clock-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE,UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();path=ROOT/'analysis/firmware/os-extracted/fs/Windows/saf7730wav.dll'
assert sha(path)=='ebbe4d73617c054eb06705bfcace52f4a4a4d3c09690093019ea6818b0cbd33a'
pe=pefile.PE(str(path));base=pe.OPTIONAL_HEADER.ImageBase;assert base==0xc0870000
core=ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll';exports={e.ordinal:e.name.decode() for e in pefile.PE(str(core)).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(base,(pe.OPTIONAL_HEADER.SizeOfImage+4095)&~4095);u.mem_write(base,pe.get_memory_mapped_image());u.mem_map(0x11000000,0x20000);u.mem_map(0x20000000,0x100000);u.mem_map(0x21000000,0x10000)
api={};observed=[];writes=[]
for index,entry in enumerate(e for d in pe.DIRECTORY_ENTRY_IMPORT for e in d.imports):
 name=entry.name.decode() if entry.name else exports[entry.ordinal];target=0x11000000+index*4;api[target]=name;u.mem_write(entry.address,struct.pack('<I',target))
def ret(value):u.reg_write(UC_ARM_REG_R0,value&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
def hook(uc,pc,size,data):
 if pc==0xc0879930:observed.append('ADC gain read (fixture)');ret(0)
 elif pc in api:
  name=api[pc];observed.append(name)
  if name in ['Sleep','NKDbgPrintfW']:ret(0)
  elif name in ['__rt_udiv','__rt_udiv64by64']:raise AssertionError('unexpected external division '+name)
  else:raise AssertionError('unexpected API '+name)
def written(uc,kind,address,size,value,data):
 if 0x21000000<=address<0x21010000:writes.append([address,size,value])
u.hook_add(UC_HOOK_CODE,hook);u.hook_add(UC_HOOK_MEM_WRITE,written)
def put(address,value):u.mem_write(address,struct.pack('<I',value&0xffffffff))
def word(address):return struct.unpack('<I',u.mem_read(address,4))[0]
def call(address,args):
 stack=0x200ff000
 for r,v in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3],args):u.reg_write(r,v)
 for i,v in enumerate(args[4:]):put(stack+i*4,v)
 u.reg_write(UC_ARM_REG_SP,stack);u.reg_write(UC_ARM_REG_LR,0x11010000);u.emu_start(address,0x11010000,count=100000);assert u.reg_read(UC_ARM_REG_PC)==0x11010000
rates=[];context=0x20000000
for rate in [8000,11025,16000,22000,22050,24000,32000,44100,48000]:
 put(context+0x28,rate);call(0xc08737b0,[context,65536]);step=word(context+0x84);assert step==((rate*65536*0x17c70)>>33);rates.append(dict(rate=rate,pitch=word(context+0x88),Q15Step=step))
assert next(r for r in rates if r['rate']==44100)['Q15Step']==32768
configurations=[]
for rate in [16000,22050,44100,48000]:
 u.mem_write(context,bytes(0x1000));u.mem_write(0x21000000,bytes(0x10000));put(context+0x3c,0x21000000);put(context+0x40,0x21001000);put(context+0x44,0x21002000);put(context+0x30,1);writes.clear();observed.clear()
 call(0xc0878ca0,[context,0,0,1,rate]);regs={hex(off):word(0x21001000+off) for off in [0x10,0x20,0x24,0x28,0x2c,0x48]};assert regs=={'0x10':193,'0x20':1,'0x24':160,'0x28':4127,'0x2c':3907,'0x48':2562};assert observed==['Sleep','ADC gain read (fixture)','Sleep'];configurations.append(dict(inputRate=rate,device=1,registers=regs,writes=list(writes)))
pins={str(p.relative_to(ROOT)):sha(p) for p in [path,core,Path(__file__),ROOT/'analysis/internal-audio/manifest.json',ROOT/'analysis/internal-audio/corpus/saf7730wav.dll/coverage.json',ROOT/'analysis/internal-audio/corpus/saf7730wav.dll/functions/c08737b0.asm',ROOT/'analysis/internal-audio/corpus/saf7730wav.dll/functions/c0878ca0.asm']}
report=dict(passed=True,originalARMExecuted=True,driverSHA256=sha(path),imageBase=hex(base),language='ARM little-endian, Windows CE',functions={'0xc08737b0':'SetPlaybackPitchQ15','0xc0878ca0':'ConfigureAudioSerialPort'},nominalPCMRate=44100,resamplerPhaseUnit=32768,rateCases=rates,device1Configurations=configurations,sourceSHA256=pins,physicalClockMeasured=False,scope='Original driver instructions execute unchanged. Context, MMIO, Sleep and ADC gain query are fixtures. The PCM resampler has unity Q15 advance at 44.1kHz; device 1 serial registers are identical across the tested source rates. Nominal software clock contract, not a measurement of physical oscillator frequency.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','device1Configurations']},indent=2))
