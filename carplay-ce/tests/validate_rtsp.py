"""Production RTSP ARM framing/stream/response against unchanged pinned Rust."""
from pathlib import Path
import ctypes as ct,hashlib,json,random,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/rtsp-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
manifest_path=ROOT/'analysis/carplay-research/projection-reference/manifest.json';manifest=json.loads(manifest_path.read_text());reference=manifest_path.parent/'native/crates/livi-cp/src/rtsp.rs'
assert sha(reference)==manifest['files']['native/crates/livi-cp/src/rtsp.rs']['sha256']
files=[HERE/'rtsp.c',HERE/'rtsp.h',HERE/'tests/rtsp-oracle.rs',Path(__file__),manifest_path,reference]
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
(OUT/'oracle.rs').write_text((HERE/'tests/rtsp-oracle.rs').read_text().replace('@@RTSP@@',reference.as_posix()))
run(['rustc','--edition=2024','-Awarnings','-O',OUT/'oracle.rs','-o',OUT/'oracle.exe'])
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1]),p.read_text(),flags=re.M)
(OUT/'harness.c').write_text(expand(HERE/'rtsp.c')+'\nCP_RTSP_STREAM stream;CP_RTSP_VIEW view;CP_RTSP_BUILD build;\nuint32_t Seed(void){return sizeof(CP_RTSP_VIEW);}\n')
(OUT/'layout.ld').write_text('ENTRY(Seed)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',OUT/'harness.c','-o',OUT/'harness.o'])
run([zig,'build-exe',OUT/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Seed','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def call(name,*args):
 for reg,n in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3],list(args)+[0]*4):u.reg_write(reg,n)
 for i,n in enumerate(args[4:]):u.mem_write(0x7ff000+i*4,struct.pack('<I',n))
 u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols[name],0x500000,count=10000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,name
 return u.reg_read(UC_ARM_REG_R0)
class Span(ct.LittleEndianStructure):_fields_=[('offset',ct.c_uint32),('bytes',ct.c_uint32)]
class Header(ct.LittleEndianStructure):_fields_=[('name',Span),('value',Span)]
class View(ct.LittleEndianStructure):_fields_=[(n,Span) for n in ['method','path','protocol','cseq','content_type','body']]+[(n,ct.c_uint32) for n in ['header_bytes','bytes','count']]+[('headers',Header*48)]
assert call('Seed')==ct.sizeof(View)==828
DATA,BODY,FIELDS,NAME,VALUE,N,PTR=0x710000,0x750000,0x742000,0x743000,0x743100,0x744000,0x744004
vptr=symbols['view'];bptr=symbols['build'];stream=symbols['stream'];stream_data=stream+28+ct.sizeof(View)
def word(p):return struct.unpack('<I',u.mem_read(p,4))[0]
def view():return View.from_buffer_copy(bytes(u.mem_read(vptr,ct.sizeof(View))))
def parse(p):u.mem_write(DATA,p);r=call('cp_rtsp_parse',DATA,len(p),vptr);return r,view()
def span(p,s):return p[s.offset:s.offset+s.bytes]
def build():return bytes(u.mem_read(bptr+8,word(bptr)))
def hx(p):return p.hex() or '-'
rng=random.Random(0x2750);vectors=[];commands=[]
for i in range(360):
 method=['OPTIONS','GET','POST','SETUP','RECORD','TEARDOWN'][i%6];path=['*','/info','/pair-setup','/pair-verify','/auth-setup','/feedback'][i%6];protocol=['RTSP/1.0','HTTP/1.1','HTTP/1.0'][i%3]
 body=rng.randbytes(i%97);seq=str(i).encode() if i%7 else b'';content=b'application/octet-stream' if body else b''
 p=f'{method} {path} {protocol}\r\n'.encode()
 if seq:p+=b'cSeQ:\t'+seq+b' \r\n'
 if content:p+=b'Content-Type: '+content+b'\r\n'
 p+=b'Content-Length: '+str(len(body)).encode()+b'\r\nX-Lab: retained\r\n\r\n'+body
 status=[200,400,404,470,500][i%5];response=rng.randbytes(i%113);field=(b'Content-Type',b'application/x-apple-binary-plist') if i%2 else None
 vectors.append((p,seq,body,content,status,response,field));commands.append(' '.join([hx(p),str(status),hx(response)]+([hx(field[0]),hx(field[1])] if field else [])))
r=subprocess.run([str(OUT/'oracle.exe')],input=('\n'.join(commands)+'\n').encode(),capture_output=True);assert r.returncode==0,r.stderr.decode();reference_outputs=[[bytes.fromhex(v) if v!='-' else b'' for v in line.split()] for line in r.stdout.decode().splitlines()];assert len(reference_outputs)==len(vectors)
for index,((p,seq,body,content,status,response,field),ref) in enumerate(zip(vectors,reference_outputs)):
 r,v=parse(p);assert r==0 and v.bytes==len(p) and v.body.bytes==len(body)
 assert [span(p,getattr(v,n)) for n in ['method','path','protocol','cseq','content_type','body']]==ref[:6] and not ref[6]
 if field:
  u.mem_write(NAME,field[0]+b'\0');u.mem_write(VALUE,field[1]+b'\0');u.mem_write(FIELDS,struct.pack('<4I',NAME,VALUE,128,128))
 u.mem_write(BODY,response or b'\0')
 assert call('cp_rtsp_response',bptr,DATA,len(p),status,FIELDS if field else 0,int(bool(field)),BODY,len(response))==0
 assert build()==ref[7],index
 # Every message traverses a fresh owned streaming state with fragmented input.
 call('cp_rtsp_stop',stream);assert call('cp_rtsp_begin',stream,23)==0
 at=0
 while at<len(p):
  n=min([1,2,7,19,511][at%5],len(p)-at);u.mem_write(DATA,p[at:at+n]);r=call('cp_rtsp_feed',stream,23,DATA,n,100,N);assert word(N)==n and r==(0 if at+n==len(p) else 1);at+=n
 assert call('cp_rtsp_message',stream,23,PTR,vptr)==0 and word(PTR)==stream_data
 assert bytes(u.mem_read(word(PTR),view().bytes))==p
 assert call('cp_rtsp_feed',stream,23,DATA,1,100,N)==1 and word(N)==0
 assert call('cp_rtsp_consume',stream,23)==0 and not any(u.mem_read(stream_data,len(p)))
# Coalesced input is retained by its caller after the exact first prefix.
p=vectors[5][0];q=vectors[9][0];call('cp_rtsp_stop',stream);call('cp_rtsp_begin',stream,24);u.mem_write(DATA,p+q)
assert call('cp_rtsp_feed',stream,24,DATA,len(p+q),100,N)==0 and word(N)==len(p)
assert call('cp_rtsp_consume',stream,23)==5 and word(stream+16)==1
assert call('cp_rtsp_consume',stream,24)==0
assert call('cp_rtsp_feed',stream,24,DATA+len(p),len(q),100,N)==0 and word(N)==len(q)
# Full binary body, exact header ceiling, and arbitrary binary including CRLF.
p=b'POST /command RTSP/1.0\r\nContent-Length: 65536\r\n\r\n'+bytes(range(256))*256
assert parse(p)[0]==0;call('cp_rtsp_stop',stream);call('cp_rtsp_begin',stream,25)
assert call('cp_rtsp_feed',stream,25,DATA,len(p),100,N)==0 and word(N)==len(p)
assert call('cp_rtsp_response',bptr,DATA,len(p),200,0,0,DATA+len(p)-65536,65536)==0 and build().endswith(bytes(range(256))*256)
prefix=b'OPTIONS * RTSP/1.0\r\nX: ';p=prefix+b'a'*(4096-len(prefix)-4)+b'\r\n\r\n';assert len(p)==4096 and parse(p)[0]==0
bad=[b'\r\n\r\n',b'OPTIONS\r\n\r\n',b'OPTIONS *\r\n\r\n',b'OPTIONS  * RTSP/1.0\r\n\r\n',b'GET / RTSP/2.0\r\n\r\n',b'GET / RTSP/1.0 junk\r\n\r\n',b'GET /\0 RTSP/1.0\r\n\r\n']
base=b'POST /info RTSP/1.0\r\n'
for value in [b'',b'-1',b'+1',b'1x',b'65537',b'18446744073709551615',b'1, 1']:
 bad.append(base+b'Content-Length: '+value+b'\r\n\r\n')
for headers in [b'Content-Length: 0\r\ncontent-length: 0',b'CSeq: 1\r\ncseq: 2',b'Content-Type: x\r\ncontent-type: y',b'CSeq: x',b'CSeq: ',b'CSeq: '+b'1'*33,b'Bad name: x',b'Fold: a\r\n b',b'X: a\0b',b'X: \xff',b'No-colon']:
 bad.append(base+headers+b'\r\n\r\n')
bad += [base+b'X: a\r\n'*49+b'\r\n',b'x'*4096]
for p in bad:
 r,v=parse(p);assert r in [2,3],(r,p[:100]);assert not any(u.mem_read(vptr,ct.sizeof(View)))
 call('cp_rtsp_stop',stream);call('cp_rtsp_begin',stream,26);u.mem_write(DATA,p)
 assert call('cp_rtsp_feed',stream,26,DATA,len(p),100,N) in [2,3] and not word(stream+4)
 assert not any(u.mem_read(stream_data,min(len(p),4096)))
# Partial body wait, wrap-safe timeout, stale epoch and stopped lifetime.
p=base+b'Content-Length: 10\r\n\r\nabc';r,v=parse(p);assert r==1 and v.body.bytes==10 and v.bytes==len(p)+7
call('cp_rtsp_stop',stream);call('cp_rtsp_begin',stream,27);u.mem_write(DATA,p)
assert call('cp_rtsp_feed',stream,27,DATA,len(p),0xfffffff0,N)==1
assert call('cp_rtsp_tick',stream,28,0x2000)==5 and word(stream+4)==1
assert call('cp_rtsp_tick',stream,27,0x2000)==4 and not any(u.mem_read(stream_data,len(p)))
# Response-field injection, reserved/duplicate names, bad status and erasure.
p=vectors[0][0];u.mem_write(DATA,p);u.mem_write(BODY,b'prior-body')
assert call('cp_rtsp_response',bptr,DATA,len(p),200,0,0,BODY,10)==0
for name,value in [(b'CSeq',b'2'),(b'content-length',b'0'),(b'Bad Name',b'x'),(b'X',b'a\r\nInjected: y'),(b'X',b'a\0ignored')]:
 # Embedded C NUL terminates caller fields; only bytes before NUL are encoded.
 if b'\0' in value:continue
 u.mem_write(NAME,name+b'\0');u.mem_write(VALUE,value+b'\0');u.mem_write(FIELDS,struct.pack('<4I',NAME,VALUE,128,128))
 assert call('cp_rtsp_response',bptr,DATA,len(p),200,FIELDS,1,0,0)==2 and not build()
u.mem_write(NAME,b'X-Test\0');u.mem_write(VALUE,b'a\0');u.mem_write(FIELDS,struct.pack('<4I',NAME,VALUE,128,128)*2)
assert call('cp_rtsp_response',bptr,DATA,len(p),200,FIELDS,2,0,0)==2 and not build()
assert call('cp_rtsp_response',bptr,DATA,len(p),201,0,0,0,0)==2 and not build()
assert call('cp_rtsp_response',bptr,DATA,len(p),200,0,0,BODY,65537)==3 and not build()
u.mem_write(NAME,b'X\0');u.mem_write(VALUE,b'a'*4090+b'\0');u.mem_write(FIELDS,struct.pack('<4I',NAME,VALUE,128,4091))
assert call('cp_rtsp_response',bptr,DATA,len(p),200,FIELDS,1,0,0)==3 and not build()
report=dict(passed=True,compiledARM=True,upstreamCommit=manifest['commit'],typedRequestAndResponseComparisons=len(vectors),fragmentedStreamMessages=len(vectors),malformedRejections=len(bad),maximumBodyBytes=65536,maximumHeaderBytes=4096,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),oracleSHA256=sha(OUT/'oracle.exe'),scope='RTSP/HTTP wire codec and bounded stream only; unchanged Rust reference on valid inputs, stricter malformed policy, explicit clock/epoch/queue fixtures. No route dispatch, cryptography, native sockets or media.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
