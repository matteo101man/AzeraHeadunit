"""Compile one isolated QEMU USB object and relink to a new executable.
Original source, objects, launchers and running executable remain unchanged.
"""
from pathlib import Path
import hashlib,json,resource,shlex,subprocess,time
SRC=Path('/opt/vphone/src/vphone-linux/qemu');BUILD=SRC/'build'
OUT=Path('/opt/vphone/azera-qemu')/str(time.time_ns());OUT.mkdir(parents=True)
original=SRC/'hw/vmapple/vusb-pci.c';text=original.read_text()
assert text.count('bool active = virtio_device_should_start(vdev, status);')==1
assert text.count('if (!s->active) {')==2
patched=text.replace('bool active = virtio_device_should_start(vdev, status);',
    '/* Pausing the VM stops DMA, not USB presence. Only DRIVER_OK changes\n'
    '     * identify a real guest controller reset. */\n'
    '    bool active = (status & VIRTIO_CONFIG_S_DRIVER_OK) != 0;')
patched=patched.replace('if (!s->active) {','if (!s->active || !vdev->vm_running) {')
source=OUT/'vusb-pci.c';source.write_text(patched)
rows=json.loads((BUILD/'compile_commands.json').read_text());record=[r for r in rows if r['file'].endswith('/vusb-pci.c')];assert len(record)==1
compile=shlex.split(record[0]['command']);obj=OUT/'hw_vmapple_vusb-pci.c.o'
for flag,value in (('-o',str(obj)),('-c',str(source)),('-MF',str(OUT/'object.d')),('-MQ',str(obj))):compile[compile.index(flag)+1]=value
compile[1:1]=['-iquote',str(original.parent)]
subprocess.run(compile,cwd=BUILD,check=True)
database=subprocess.run(['ninja','-t','compdb','-x'],cwd=BUILD,capture_output=True,text=True,check=True)
record=[r for r in json.loads(database.stdout) if r.get('output')=='qemu-system-aarch64'];assert len(record)==1
link=shlex.split(record[0]['command']);old='libsystem.a.p/hw_vmapple_vusb-pci.c.o';assert link.count(old)==1
link[link.index(old)]=str(obj);exe=OUT/'qemu-system-aarch64'
link[link.index('-o')+1]=str(exe);link.append('-Wl,--no-keep-memory')
inputs=[BUILD/arg for arg in link[1:] if (BUILD/arg).is_file() and arg!=str(exe)]
before={str(p):(p.stat().st_size,p.stat().st_mtime_ns) for p in inputs}
subprocess.run(link,cwd=BUILD,check=True)
assert all((p.stat().st_size,p.stat().st_mtime_ns)==before[str(p)] for p in inputs),'A build input changed while linking'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
assert original.read_text()==text,'Original USB source changed during the build'
version=subprocess.run([str(exe),'--version'],capture_output=True,text=True,check=True).stdout.splitlines()[0]
report={'built':True,'executable':str(exe),'executableSHA256':sha(exe),'version':version,
    'originalSource':str(original),'originalSourceSHA256':sha(original),'patchedSource':str(source),'patchedSourceSHA256':sha(source),
    'objectSHA256':sha(obj),'producerSHA256':sha(Path(__file__)),'originalFilesModified':False,
    'linkInputMetadataUnchanged':True,'maxBuildRSSKiB':resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss,
    'scope':'Private relink from the existing QEMU build inputs, replacing only vusb-pci.o; runtime pause/resume and iOS acceptance remain required.'}
(OUT/'commands.json').write_text(json.dumps({'compile':compile,'link':link},indent=2)+'\n')
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n')
Path('/mnt/d/AzeraEmulators/ios-qemu-build.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
