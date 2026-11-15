"""Build unchanged plain-C h264bsd and bounded adapter for freestanding ARM CE."""
from pathlib import Path
import hashlib,json,subprocess
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/h264';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();manifest_path=HERE/'third_party/h264bsd/manifest.json';meta=json.loads(manifest_path.read_text());assert meta['commit']=='42bcb5d753ad86d84903354bf3c68423c28adb7b'
for name,j in meta['files'].items():assert sha(manifest_path.parent/name)==j['sha256'],name
sources=sorted((manifest_path.parent/'src').glob('*.c'))+[HERE/'h264-software.c',HERE/'yuv-rgb565.c'];inputs=[*sources,HERE/'h264-software.h',HERE/'yuv-rgb565.h',HERE/'h264-port/stdlib.h',HERE/'h264-port/memory.h',manifest_path,Path(__file__)]+[manifest_path.parent/n for n in meta['files']];pins={str(p.relative_to(ROOT)):sha(p) for p in inputs};objects=[];zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for p in sources:
 obj=OUT/(p.stem+'.o');cmd=[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fshort-wchar','-fno-builtin','-fno-pic','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-ffunction-sections','-fdata-sections','-I',HERE/'h264-port','-I',manifest_path.parent/'src','-c',p,'-o',obj];r=subprocess.run(list(map(str,cmd)),capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace');objects.append(obj)
archive=OUT/'libazera-h264.a';subprocess.run([str(zig),'ar','rcs',str(archive),*map(str,objects)],check=True)
report=dict(passed=True,compiledARM=True,sourceSHA256=pins,archive=str(archive),archiveSHA256=sha(archive),archiveBytes=archive.stat().st_size,objectCount=len(objects),freestanding=True,SIMDRequired=False,backendCommit=meta['commit'],nativePlaybackTested=False)
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
