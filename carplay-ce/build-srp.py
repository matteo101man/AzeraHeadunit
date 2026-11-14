"""Build the unchanged pinned BearSSL i15 subset and bounded SRP server for CE."""
from pathlib import Path
import hashlib,json,subprocess
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/srp';OUT.mkdir(parents=True,exist_ok=True)
BACK=HERE/'third_party/bearssl';COMMIT='7bea48e5e850ab4cafbe68d3765cdaba13a86d6f'
def run(args):
 r=subprocess.run(list(map(str,args)),capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace');return r.stdout.decode().strip()
assert run(['git','-C',BACK,'rev-parse','HEAD'])==COMMIT;run(['git','-C',BACK,'diff','HEAD','--exit-code'])
sources=[HERE/'srp.c',HERE/'srp-runtime.c',BACK/'src/codec/ccopy.c',*[BACK/'src/int'/('i15_'+n+'.c') for n in ['add','sub','decode','bitlen','decmod','encode','iszero','fmont','tmont','montmul','muladd','ninv15','modpow2']]]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();inputs=[*sources,HERE/'srp.h',HERE/'srp-port/string.h',HERE/'crypto.h',BACK/'LICENSE.txt',Path(__file__),*BACK.glob('inc/*.h'),*BACK.glob('src/*.h')];pins={str(p.relative_to(ROOT)):sha(p) for p in inputs}
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';objects=[]
for i,p in enumerate(sources):
 obj=OUT/(str(i)+'-'+p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-fno-pic','-fno-stack-protector','-ffunction-sections','-fdata-sections','-DBR_CT_MUL15=1','-Dmemcpy=cp_srp_memcpy','-Dmemset=cp_srp_memset','-Dmemmove=cp_srp_memmove','-I',HERE/'srp-port','-I',BACK/'inc','-I',BACK/'src','-c',p,'-o',obj]);objects.append(obj)
archive=OUT/'libazera-srp.a';run([zig,'ar','rcs',archive,*objects]);report=dict(passed=True,compiledARM=True,backendRepo='https://www.bearssl.org/git/BearSSL',backendCommit=COMMIT,sourceSHA256=pins,archive=str(archive),archiveSHA256=sha(archive),archiveBytes=archive.stat().st_size,objectCount=len(objects),freestanding=True,heapUsed=False,BR_CT_MUL15=1,constantTimeTargetProven=False,physicalPhoneTested=False)
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
