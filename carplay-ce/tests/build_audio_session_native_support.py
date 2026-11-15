"""Build production session modules plus an explicit TCP fixture boundary."""
from pathlib import Path
import hashlib,json,subprocess
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/audio-session-native-support';OUT.mkdir(parents=True,exist_ok=True);sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
network_path=HERE/'build/ip6/build.json';network=json.loads(network_path.read_text());assert network['passed'];network_archive=Path(network['archive']);assert sha(network_archive)==network['archiveSHA256']
pins=dict(network['sourceSHA256'])
for name,h in pins.items():assert sha(ROOT/name)==h,name
files=['control-channel','rtsp','receiver-info','bplist','pair-verify','pair-setup','tlv8','control-cipher','bplist-view','screen-offer','screen-stream','screen-stream-ip6','screen-setup','timing','timing-ip6','event-ip6','session-setup','audio-offer','audio-session']
paths=[HERE/(name+'.c') for name in files];objects=[];zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
common=[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE]
def run(args):
 r=subprocess.run([str(x) for x in args],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
for p in paths:
 obj=OUT/(p.stem+'.o');run([*common,'-c',p,'-o',obj]);objects.append(obj)
archive=OUT/'libaudio-session-native.a';run([zig,'ar','rcs',archive,*objects])
names=['state','peer','listen','unlisten','read','write','close','abort'];defines=['-Dcp_ip6_tcp_'+name+'=fixture_unused_tcp_'+name for name in names]
wrapper=OUT/'ip6-udp.o';run([*common,*defines,'-fshort-wchar','-I',HERE/'ip6-port','-I',HERE/'third_party/lwip/src/include','-c',HERE/'ip6.c','-o',wrapper])
for p in [*paths,*[HERE/(name+'.h') for name in files],HERE/'audio-ip6.h',HERE/'audio-stream.h',Path(__file__),network_path,network_archive]:pins[str(p.relative_to(ROOT))]=sha(p)
report=dict(passed=True,sourceSHA256=pins,archive=str(archive),archiveSHA256=sha(archive),networkWrapper=str(wrapper),networkWrapperSHA256=sha(wrapper),TCPBoundaryMocked=True,TCPExportDefines=defines,originalIPv6SourceModified=False,scope='Production session modules. Private compile of original IPv6 wrapper only renames TCP exports so fixture TCP metadata/listeners can coexist with real lwIP UDP. No guest or normal emulator modification.')
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print('Native session support built')
