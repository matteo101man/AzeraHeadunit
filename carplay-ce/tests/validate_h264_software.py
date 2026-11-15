"""Actual freestanding ARM H264 decode versus independently generated FFmpeg pixels."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/h264-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
from screen_native_vectors import create,pixels
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def run(cmd):
 r=subprocess.run(list(map(str,cmd)),capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
run([sys.executable,HERE/'build-h264.py']);build=json.loads((HERE/'build/h264/build.json').read_text());pins=dict(build['sourceSHA256']);archive=Path(build['archive']);assert sha(archive)==build['archiveSHA256']
for p in [archive,HERE/'build/h264/build.json',HERE/'tests/h264-software-arm.c',Path(__file__),HERE/'tests/screen_native_vectors.py']:pins[str(p.relative_to(ROOT))]=sha(p)
assets=OUT/'vectors';assets.mkdir(exist_ok=True);vectors=create(assets)
for p in assets.iterdir():
 if p.is_file():pins[str(p.relative_to(ROOT))]=sha(p)
expected=pixels(vectors['ffmpeg'],assets/'source.h264');assert hashlib.sha256(expected).hexdigest()==vectors['decodedSHA256']
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',HERE/'tests/h264-software-arm.c','-o',OUT/'fixture.o']);run([zig,'build-exe',OUT/'fixture.o',archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x2000000);u.mem_map(0x3000000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(n,v):u.mem_write(symbols[n],struct.pack('<I',v))
def word(n):return struct.unpack('<I',u.mem_read(symbols[n],4))[0]
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x30ff000);u.reg_write(UC_ARM_REG_LR,0x1f00000);u.emu_start(symbols['Run'],0x1f00000,count=400000000);assert u.reg_read(UC_ARM_REG_PC)==0x1f00000,('ARM instruction budget',op);return u.reg_read(UC_ARM_REG_R0)
def meta():call(7);return list(struct.unpack('<32I',u.mem_read(symbols['meta'],128)))
def load(p):u.mem_write(symbols['input'],bytes(p));put('input_bytes',len(p))
def start():call(6);put('epoch',71);put('now',1000);put('pool_bytes',8*1024*1024);assert call(0)==0
def configure():load((assets/'config.expected').read_bytes());assert call(1)==0,meta()
checks=[];start();assert call(9)==1;configure();assert meta()[1]==1 and meta()[5:7]==[800,480];decoded=bytearray();ticks=[]
for i in range(1,7):
 p=(assets/f'frame-{i}.expected').read_bytes();load(p);assert call(2)==0,meta();begin=time.monotonic()
 for _ in range(300):
  r=call(3);assert r in [0,1],(i,r,meta())
  if call(4)==0:break
 else:raise AssertionError(('no output',i,meta()))
 ticks.append(round(time.monotonic()-begin,4));assert word('view_bytes')==800*480*3//2;frame=bytes(u.mem_read(word('view'),word('view_bytes')));assert frame==expected[(i-1)*len(frame):i*len(frame)],('pixel mismatch',i,hashlib.sha256(frame).hexdigest());decoded.extend(frame);assert call(2)==1;put('token',word('view_token'));assert call(5)==0
 # Finish any trailer NAL before accepting another access unit.
 for _ in range(300):
  if not meta()[3]:break
  assert call(3) in [0,1]
 assert not meta()[3]
checks.append('six real 800x480 Baseline access units decode on ARM to exact independent FFmpeg YUV420 pixels with retained-frame backpressure')
peak=meta()[8];assert hashlib.sha256(decoded).hexdigest()==vectors['decodedSHA256'];assert call(6)==0 and call(8)==1
checks.append('single active decoder admission and complete bounded-pool/input wipe on stop')
# Protocol/admission and borrowed-output failures must not expose stale pixels.
config=(assets/'config.expected').read_bytes();frame=(assets/'frame-1.expected').read_bytes()
for bad,want in [(bytes([1,100])+config[2:],5),(config[:6]+b'\xff\xff'+config[8:],2),(config[:-1],2)]:
 start();load(bad);assert call(1)==want and call(8)==1
start();configure();load(frame[:-1]);assert call(2)==2 and call(8)==1
start();configure();bad=bytearray(frame);bad[4]|=128;load(bad);assert call(2)==2 and call(8)==1
checks.append('unsupported AVCC profile, truncated configuration, bad NAL lengths and forbidden-bit frames fail closed and erase retained data')
start();configure();put('input_bytes',1048577);assert call(2)==4 and call(8)==1
start();configure();load(b'\0\0\0\2\x67\0');assert call(2)==5 and call(8)==1
call(6);put('max_width',640);assert call(0)==0;load(config);assert call(1)==5 and call(8)==1;put('max_width',800)
call(6);put('pool_bytes',1048576);u.mem_write(symbols['pool']+1048576,bytes([85])*64);assert call(0)==0;configure();load(frame);assert call(2)==0
for _ in range(300):
 r=call(3)
 if r>1:break
assert r==4 and call(8)==1 and bytes(u.mem_read(symbols['pool']+1048576,64))==bytes([85])*64
checks.append('in-band parameter changes and oversize dimensions are rejected; exhausted bounded pool never writes beyond its declared capacity')
start();configure();load(frame);assert call(2)==0
for _ in range(300):
 assert call(3) in [0,1]
 if call(4)==0:break
else:raise AssertionError('missing held-frame test output')
held=bytes(u.mem_read(word('view'),word('view_bytes')));saved_token=word('view_token');put('epoch',72);assert call(4)==3 and not word('view') and not word('view_bytes');put('epoch',71);assert call(4)==0 and word('view_token')==saved_token;put('token',saved_token-1);assert call(5)==3;assert call(3)==1 and bytes(u.mem_read(word('view'),word('view_bytes')))==held
assert call(11)==0;rgb_bytes=bytes(u.mem_read(symbols['rgb'],800*480*2))
put('now',11000);assert call(3)==6 and call(8)==1;assert call(10)==2
checks.append('stale epoch/token cannot borrow or consume a frame; held pixels remain stable and expire with complete buffer erasure')
def rgb_reference(yuv,w,h,full,matrix):
 n=w*h;out=bytearray();ys=256 if full else 298
 rv,gu,gv,bu=((403,48,120,475) if full else (459,55,136,541)) if matrix==1 else ((359,88,183,454) if full else (409,100,208,516))
 clip=lambda v:max(0,min(255,v))
 for y in range(h):
  for x in range(w):
   uv=(y//2)*(w//2)+x//2;u=yuv[n+uv]-128;v=yuv[n+n//4+uv]-128;base=ys*(yuv[y*w+x]-(0 if full else 16));r=clip((base+rv*v+128)>>8);g=clip((base-gu*u-gv*v+128)>>8);b=clip((base+bu*u+128)>>8);out.extend(struct.pack('<H',((r>>3)<<11)|((g>>2)<<5)|(b>>3)))
 return bytes(out)
assert rgb_bytes==rgb_reference(expected[:800*480*3//2],800,480,0,2)
for full in [0,1]:
 for matrix in [1,2,5,6]:
  for values in [(16,16,16,16,128,128),(235,235,235,235,128,128),(0,255,63,192,0,255)]:
   put('full_range',full);put('matrix',matrix);load(bytes(values));assert call(12)==0 and bytes(u.mem_read(symbols['rgb'],8))==rgb_reference(bytes(values),2,2,full,matrix)
put('matrix',9);assert call(12)==2;put('matrix',2);put('rgb_width',3);assert call(12)==2
checks.append('integer RGB565 conversion matches independent planar reference for a full WVGA frame and 24 range/matrix/color-edge vectors; invalid geometry and matrix reject')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,contextBytes=meta()[13],sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),backendCommit=build['backendCommit'],frames=6,width=800,height=480,decodedBytes=len(decoded),decodedSHA256=hashlib.sha256(decoded).hexdigest(),peakPoolBytes=peak,poolCapacityBytes=8*1024*1024,ARMEmulationWallSecondsPerFrame=ticks,physicalPerformanceMeasured=False,nativeCEPlaybackTested=False,hardwareDecoderTested=False,integerRGB565Tested=True)
(OUT/'decoded.yuv').write_bytes(decoded);(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
