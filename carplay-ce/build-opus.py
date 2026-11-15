"""Pinned portable fixed-point Opus for ARMv4T; build cache/source stay on D:."""
from pathlib import Path
import concurrent.futures,hashlib,json,re,subprocess
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
COMMIT='ddbe48383984d56acd9e1ab6a090c54ca6b735a6'
SOURCE=Path('D:/AzeraEmulators/opus-source-1.5.2');OUT=Path('D:/AzeraEmulators/opus-arm-1.5.2');OUT.mkdir(parents=True,exist_ok=True)
if not SOURCE.exists():subprocess.run(['git','clone','--depth','1','--branch','v1.5.2','--single-branch','https://github.com/xiph/opus.git',str(SOURCE)],check=True)
assert subprocess.check_output(['git','-C',str(SOURCE),'rev-parse','HEAD'],text=True).strip()==COMMIT
assert subprocess.check_output(['git','-C',str(SOURCE),'rev-parse','refs/tags/v1.5.2'],text=True).strip()=='5ec2f3c915d0529b94a3a302969c673531654824'
assert not subprocess.check_output(['git','-C',str(SOURCE),'status','--porcelain'],text=True).strip(),'Pinned codec source was modified'
def variable(file,name):
 text=(SOURCE/file).read_text().replace('\\\n',' ')
 match=re.search(r'^'+re.escape(name)+r'\s*=([^\n]+)',text,re.M);assert match,name
 return match[1].split()
names=variable('opus_sources.mk','OPUS_SOURCES')+variable('celt_sources.mk','CELT_SOURCES')+variable('silk_sources.mk','SILK_SOURCES')+variable('silk_sources.mk','SILK_SOURCES_FIXED')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
flags=['cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-ffunction-sections','-fdata-sections','-DOPUS_BUILD','-DFIXED_POINT','-DDISABLE_FLOAT_API','-DVAR_ARRAYS','-DCUSTOM_SUPPORT']
for include in [HERE/'opus-port/include',SOURCE/'include',SOURCE/'celt',SOURCE/'silk',SOURCE/'silk/fixed']:flags+=['-I',str(include)]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
headers={str(p.relative_to(SOURCE)):sha(p) for p in SOURCE.rglob('*.h')}
port={str(p.relative_to(ROOT)):sha(p) for p in (HERE/'opus-port/include').glob('*.h')}
stamp=hashlib.sha256(json.dumps([flags,headers,port],sort_keys=True).encode()).hexdigest()
def compile(name):
 source=SOURCE/name;obj=OUT/(name.replace('/','_')+'.o');pin=OUT/(obj.name+'.sha');digest=sha(source)+stamp
 if not obj.exists() or not pin.exists() or pin.read_text()!=digest:
  r=subprocess.run([str(zig),*flags,'-c',str(source),'-o',str(obj)],capture_output=True,text=True)
  if r.returncode:raise RuntimeError(name+'\n'+r.stderr[-4000:])
  pin.write_text(digest)
 return obj
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:objects=list(pool.map(compile,names))
archive=OUT/'libazera-opus.a';subprocess.run([str(zig),'ar','rcs',str(archive),*map(str,objects)],check=True)
report=dict(built=True,compiledARM=True,version='1.5.2',commit=COMMIT,fixedPoint=True,floatAPI=False,portableC=True,archive=str(archive),archiveSHA256=sha(archive),sourceSHA256={name:sha(SOURCE/name) for name in names},headerSHA256=headers,portSHA256=port,producerSHA256=sha(Path(__file__)))
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n')
local=HERE/'build/opus';local.mkdir(parents=True,exist_ok=True);(local/'build.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','headerSHA256','portSHA256']},indent=2))
